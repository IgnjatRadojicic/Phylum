using System.Diagnostics.CodeAnalysis;

namespace Phylum.Launcher.Application.Common;

#pragma warning disable CA2225 // The conversions are the point: a use case returns its value or its error as it is

/// <summary>What came of something the player asked for: a value, or the reason why not. Faults still throw.</summary>
public readonly record struct Result<TValue, TError>
    where TValue : class
    where TError : struct, Enum
{
    private Result(TValue? value, TError? error) => (Value, Error) = (value, error);

    public TValue? Value { get; }

    public TError? Error { get; }

    [MemberNotNullWhen(true, nameof(Value))]
    [MemberNotNullWhen(false, nameof(Error))]
    public bool IsSuccess => Value is not null;

    public static implicit operator Result<TValue, TError>(TValue value) => new(value, null);

    public static implicit operator Result<TValue, TError>(TError error) => new(null, error);
}
