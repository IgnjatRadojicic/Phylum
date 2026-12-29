using Microsoft.AspNetCore.Mvc;
using Microsoft.AspNetCore.Mvc.RazorPages;
using Phylum.Panel.Accounts;
using Phylum.Panel.Server;
using Phylum.Switch;

namespace Phylum.Panel.Pages;

internal sealed class OverviewModel(SwitchLine line, DiaryKeeper diary) : PageModel
{
    public string? Problem { get; private set; }

    public async Task<IActionResult> OnPostAsync(SwitchAct? act)
    {
        if (act is not { } wanted || !Enum.IsDefined(wanted))
        {
            return BadRequest();
        }
        if (!await line.DoAsync(wanted))
        {
            Problem = "That did not work: the switch is still busy with the last order, or it does not answer.";
            return Page();
        }
        await diary.WriteAsync(User.Identity!.Name!, wanted switch
        {
            SwitchAct.Start => "started the server",
            SwitchAct.Stop => "stopped the server",
            _ => "restarted the server",
        });
        return Redirect("/");  // So that loading the page again does not do it again
    }
}
