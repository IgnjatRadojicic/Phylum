# Releasing Phylum

A launcher takes only updates that are signed. The key for that is not on GitHub, so whoever gets into the account there cannot publish anything that launchers take. They could still
change the code and wait for you to sign it. So the last look before you sign is yours, and it counts.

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

It compares every file of the draft with the lists, and asks GitHub for the proof that each was built by our workflow from a commit on `main`. The code in your folder has to have that
commit too. Then it shows **every commit since the last version that you signed**, and by themselves the changed files that decide what is built and what launchers accept. If you do not
know one of them, stop: somebody else may have put it there. It publishes after you have typed the version and the key's password.

Never press "Publish" on GitHub: without a signature, launchers say that the update is not ours.

## If something happens to a key

- **The daily one is lost:** make another with `new-daily` and commit its public half. Sign the next version with the spare: `publish 0.1.16 --key /media/STICK/phylum-spare.pem`. Players notice
  nothing. From the version after that on, the new daily key does it.
- **The daily one was stolen:** the same, at once. Launchers that have not updated yet still trust the thief.
- **Leave the version that brought a new key on GitHub.** A launcher that was not used for a while does not know the new key. It takes that version first, and the newest after it.
- **The spare is lost too, or was stolen:** players have to install the next version by hand.
