using Microsoft.AspNetCore.Mvc.RazorPages;
using Microsoft.EntityFrameworkCore;
using Phylum.Panel.Accounts;

namespace Phylum.Panel.Pages;

internal sealed class DiaryModel(PanelDb db) : PageModel
{
    private const int Most = 200;

    public IReadOnlyList<DiaryEntry> Entries { get; private set; } = [];

    public async Task OnGetAsync() => Entries = await db.Diary.AsNoTracking().OrderByDescending(entry => entry.Id).Take(Most).ToListAsync(HttpContext.RequestAborted);
}
