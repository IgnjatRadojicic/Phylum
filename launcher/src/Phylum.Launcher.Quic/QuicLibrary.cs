using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Quic;

namespace Phylum.Launcher.Quic;

/// <summary>Microsoft's library for encrypted connections (MsQuic), opened once and kept until the program ends.</summary>
internal static unsafe class QuicLibrary
{
    /// <summary>Both sides name it in the handshake. A launcher that speaks another version is turned away there.</summary>
    private static readonly byte[] Protocol = Encoding.ASCII.GetBytes("phylum/1");

    private static readonly Lazy<nint> Api = new(OpenApi), Registration = new(OpenRegistration);

    public static ref QUIC_API_TABLE Table => ref *(QUIC_API_TABLE*)Api.Value;

    /// <summary>
    /// Under a name of our own: .NET brings a msquic.dll as well, which uses the encryption of Windows. That one cannot
    /// do it on Windows 10.
    /// </summary>
    private static nint OpenApi()
    {
        NativeLibrary.SetDllImportResolver(typeof(MsQuic).Assembly, (name, assembly, _) =>
            name == "msquic"
                ? NativeLibrary.Load(Path.Combine(AppContext.BaseDirectory, OperatingSystem.IsWindows() ? "phylum-quic.dll" : "libphylum-quic.so"))
                : 0);
        return (nint)MsQuic.Open();
    }

    private static nint OpenRegistration()
    {
        var name = stackalloc sbyte[] { (sbyte)'p', (sbyte)'h', (sbyte)'y', (sbyte)'l', (sbyte)'u', (sbyte)'m', 0 };
        var config = new QUIC_REGISTRATION_CONFIG { AppName = name, ExecutionProfile = QUIC_EXECUTION_PROFILE.LOW_LATENCY };
        QUIC_HANDLE* handle;
        MsQuic.ThrowIfFailure(Table.RegistrationOpen(&config, &handle), "registration");
        // Whoever calls has to show first that they are where they say (Retry). Else packets with made-up senders take all places of
        // the listener. The library does it by itself only once calls fill so much of the memory, so: from nothing on
        ushort percent = 0;
        MsQuic.ThrowIfFailure(Table.SetParam(null, MsQuic.QUIC_PARAM_GLOBAL_RETRY_MEMORY_PERCENT, sizeof(ushort), &percent), "retry");
        return (nint)handle;
    }

    public static QUIC_HANDLE* Handle => (QUIC_HANDLE*)Registration.Value;

    /// <summary>What a connection may do, and the key it shows. To be closed with <c>ConfigurationClose</c>.</summary>
    public static QUIC_HANDLE* OpenConfiguration(PeerIdentity identity, bool isClient)
    {
        var settings = new QUIC_SETTINGS
        {
            HandshakeIdleTimeoutMs = 10_000,
            IdleTimeoutMs = 30_000,
            DisconnectTimeoutMs = 15_000,
            KeepAliveIntervalMs = 5_000,      // Routers forget a quiet connection
            PeerBidiStreamCount = 1,          // For the launchers' own talk. The game's come once somebody is let in (QuicLink.AllowStreams)
            DatagramReceiveEnabled = 1,
            PacingEnabled = 0,                // A level's packets are few and small, and must not wait
        };
        settings.IsSet.HandshakeIdleTimeoutMs = settings.IsSet.IdleTimeoutMs = settings.IsSet.DisconnectTimeoutMs = 1;
        settings.IsSet.KeepAliveIntervalMs = settings.IsSet.PeerBidiStreamCount = 1;
        settings.IsSet.DatagramReceiveEnabled = settings.IsSet.PacingEnabled = 1;

        QUIC_HANDLE* handle;
        fixed (byte* name = Protocol)
        {
            var protocol = new QUIC_BUFFER { Buffer = name, Length = (uint)Protocol.Length };
            MsQuic.ThrowIfFailure(Table.ConfigurationOpen(Handle, &protocol, 1, &settings, (uint)sizeof(QUIC_SETTINGS), null, &handle), "configuration");
        }

        fixed (byte* pair = identity.Pkcs12)
        {
            var container = new QUIC_CERTIFICATE_PKCS12 { Asn1Blob = pair, Asn1BlobLength = (uint)identity.Pkcs12.Length };
            var credential = new QUIC_CREDENTIAL_CONFIG
            {
                Type = QUIC_CREDENTIAL_TYPE.CERTIFICATE_PKCS12,
                // Nobody signs our certificates. The handshake proves that the other side holds the key in its own, and
                // QuicLink compares that key itself
                Flags = QUIC_CREDENTIAL_FLAGS.INDICATE_CERTIFICATE_RECEIVED | QUIC_CREDENTIAL_FLAGS.NO_CERTIFICATE_VALIDATION
                    | QUIC_CREDENTIAL_FLAGS.USE_PORTABLE_CERTIFICATES
                    | (isClient ? QUIC_CREDENTIAL_FLAGS.CLIENT : QUIC_CREDENTIAL_FLAGS.REQUIRE_CLIENT_AUTHENTICATION),
            };
            credential.CertificatePkcs12 = &container;
            var status = Table.ConfigurationLoadCredential(handle, &credential);
            if (MsQuic.StatusFailed(status))
            {
                Table.ConfigurationClose(handle);
                MsQuic.ThrowIfFailure(status, "certificate");
            }
        }
        return handle;
    }

    public static int Listen(QUIC_HANDLE* listener, QuicAddr* place)
    {
        fixed (byte* name = Protocol)
        {
            var protocol = new QUIC_BUFFER { Buffer = name, Length = (uint)Protocol.Length };
            return Table.ListenerStart(listener, &protocol, 1, place);
        }
    }
}
