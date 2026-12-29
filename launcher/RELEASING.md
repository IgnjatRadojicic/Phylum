# Releasing Phylum

A launcher takes only updates that are signed. The key for that is not on GitHub, so whoever gets into the account there cannot give players anything.

## Once: the keys

In a terminal of your own, in this folder, with a stick plugged in:

```
dotnet run --project src/Phylum.Release -- new-keys /media/STICK
```

- **The daily key** stays on this computer, in `~/.config/phylum-release/daily.pem`.
- **The spare** goes to the stick, `phylum-spare.pem`. Keep it in another place than the computer.
- **Their public halves** are in `src/Phylum.Launcher.Infrastructure/Updates/Keys`. Commit both. Every launcher built from then on knows them and takes either.

Without these two files a launcher takes no update at all. So make them before the first public release.

## Each release

1. On GitHub, start "Release Phylum" with the new version. It ends with a draft that nobody sees.
2. Try the draft out.
3. Here: `dotnet run --project src/Phylum.Release -- publish 0.1.15`

It downloads the draft, compares every file with the lists, and asks GitHub for the proof that each was built by our workflow from a commit on `main`. Then it shows that commit. **Look at it:** what you sign is what everybody gets. It publishes after you have typed the version and the key's password.

Never press "Publish" on GitHub: without a signature, launchers say that the update is not ours.

## If something happens to a key

- **The daily one is lost:** `publish 0.1.16 --key /media/STICK/phylum-spare.pem`. Players notice nothing. Then make a new daily key, and put its public half in place of the old one.
- **The daily one was stolen:** the same, at once, and without the old public half in that version. Launchers that have not updated yet still trust the thief.
- **Both are gone:** players have to install the next version by hand.
