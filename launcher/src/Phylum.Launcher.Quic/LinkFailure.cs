namespace Phylum.Launcher.Quic;

/// <summary>Why there is no connection.</summary>
public enum LinkFailure
{
    /// <summary>Nothing came back: a wrong address, or a router or firewall in the way.</summary>
    NoAnswer,

    /// <summary>The computer is there, but nobody listens on that port, or they do not want us.</summary>
    Refused,

    /// <summary>Somebody answers, but not the one with this key.</summary>
    WrongKey,

    /// <summary>The library's own reason.</summary>
    Other,
}
