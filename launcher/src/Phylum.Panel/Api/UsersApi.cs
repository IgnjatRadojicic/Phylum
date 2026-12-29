using System.Security.Claims;
using Microsoft.AspNetCore.Identity;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Api;

internal sealed record UserView(string Name, string Role, DateTime? LastSignInAt);

internal sealed record InvitationView(long Id, string Note, string MadeBy, DateTime EndsAt);

internal sealed record UsersView(IReadOnlyList<UserView> Users, IReadOnlyList<InvitationView> Invitations);

internal sealed record InvitationForm(string? Note);

/// <param name="Code">Told only this once.</param>
/// <param name="Origin">Where the panel is on the internet. Null: only where the admin sees it.</param>
internal sealed record NewInvitation(string Code, DateTime EndsAt, string? Origin);

/// <summary>Who may sign in here. For an admin alone.</summary>
internal static class UsersApi
{
    private const int LongestNote = 64;

    public static void MapUsers(this WebApplication app)
    {
        var users = app.MapGroup("/api/users").RequireAuthorization(PanelApp.AdminOnly);
        users.MapGet("", async (PanelDb db, Invitations invitations, CancellationToken cancellation) => new UsersView(
            await db.Users.AsNoTracking().OrderByDescending(user => user.Role).ThenBy(user => user.UserName).Select(user => new UserView(user.UserName!, user.Role.ToString(), user.LastSignInAt)).ToListAsync(cancellation),
            [.. (await invitations.OpenAsync(cancellation)).Select(one => new InvitationView(one.Id, one.Note, one.MadeBy, one.EndsAt))]));
        users.MapDelete("/{name}", RemoveAsync);
        users.MapPost("/invitations", InviteAsync);
        users.MapDelete("/invitations/{id:long}", async (long id, ClaimsPrincipal who, Invitations invitations, DiaryKeeper diary, CancellationToken cancellation) =>
        {
            if (!await invitations.TakeBackAsync(id, cancellation))
            {
                return Results.NotFound(new Trouble("That link was used or has ended"));
            }
            await diary.WriteAsync(who.Identity!.Name!, "took back a link for a moderator");
            return Results.NoContent();
        });
    }

    private static async Task<IResult> InviteAsync(InvitationForm form, ClaimsPrincipal who, Invitations invitations, PanelSettings settings, DiaryKeeper diary, CancellationToken cancellation)
    {
        var note = form.Note?.Trim() ?? "";
        if (note.Length is 0 or > LongestNote || note.Any(char.IsControl))
        {
            return Results.BadRequest(new Trouble($"Write down who it is for, in {LongestNote} letters at most"));
        }
        var (code, invitation) = await invitations.MakeAsync(note, who.Identity!.Name!, cancellation);
        await diary.WriteAsync(who.Identity!.Name!, $"made a link for a moderator: {note}");
        return Results.Ok(new NewInvitation(code, invitation.EndsAt, settings.Domain is { } domain ? $"https://{domain}" : null));
    }

    private static async Task<IResult> RemoveAsync(string name, ClaimsPrincipal who, UserManager<PanelUser> users, DiaryKeeper diary)
    {
        if (await users.FindByNameAsync(name) is not { } user)
        {
            return Results.NotFound(new Trouble($"Nobody is called {name}"));
        }
        if (user.Role != PanelRole.Moderator)
        {
            return Results.BadRequest(new Trouble("Only a moderator can be removed here. For an admin: docker compose exec panel phylum-panel forget NAME"));
        }
        if (!(await users.DeleteAsync(user)).Succeeded)
        {
            return Results.Conflict(new Trouble("That did not work. Try again"));
        }
        await diary.WriteAsync(who.Identity!.Name!, $"removed the account {user.UserName}");
        return Results.NoContent();
    }
}
