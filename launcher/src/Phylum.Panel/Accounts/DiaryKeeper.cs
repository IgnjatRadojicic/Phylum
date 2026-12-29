namespace Phylum.Panel.Accounts;

internal sealed class DiaryKeeper(PanelDb db, TimeProvider clock)
{
    public async Task WriteAsync(string who, string what)
    {
        db.Diary.Add(new DiaryEntry { At = clock.GetUtcNow().UtcDateTime, Who = who, What = what });
        await db.SaveChangesAsync(CancellationToken.None);  // Whoever closes the browser quickly is written down all the same
    }
}
