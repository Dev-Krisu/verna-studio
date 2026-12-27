# Preparing a release

## Before making the repository public

- Check the history scan on the intended default branch. Review tags, other branches, issues, pull requests, screenshots, workflow logs and downloadable artifacts for personal data. A pattern scan cannot identify every sensitive file.
- Revoke any exposed credentials before cleaning history. Keep signing keys outside the repository. Review Actions permissions, enable private vulnerability reporting and check [SECURITY.md](../SECURITY.md) from a non-maintainer account.
- Confirm the project description, license, default branch and [README](../README.md) links. Preserve upstream attribution in [AUTHORS](../AUTHORS), [COPYING](../COPYING) and [LICENSES](../LICENSES/).

## Build the candidate

1. Confirm the build version in [CMakeLists.txt](../CMakeLists.txt) and review [release notes](release-notes.md). The [1.0 plan](release-1.0.md) describes a target. Use the actual build version for filenames and tags.
2. Run **Build and test** manually on the selected commit. A tag push or a commit message containing `[release-check]` also requests the release files. The workflow never publishes a release.
3. Check the history scan, Linux tests, Windows ZIP and AppImage jobs. Download `verna-release-files` within seven days and extract it to an empty folder. Check the commit in `BUILD.txt`. The workflow verifies the original checksums, gives the Windows ZIP a space-free name, archives the same source revision and creates `SHA256SUMS`.
4. Run `sha256sum --strict -c SHA256SUMS` from that folder. Complete the [manual checklist](testing-checklist.md) for both packages and record the results against that commit. Test a real audio device and an export. Review the screenshots before sharing them.
5. Check redistribution terms for bundled codecs, fonts, libraries and helper executables. The package inventories in `share/windows-build-packages.txt` and `usr/share/linux-build-packages.txt` describe the build environments. Archive the matching dependency sources, patches, build scripts and license notices required for distribution alongside the project source. The project tarball alone covers only this repository.

## Sign and publish

Sign the final manifest on a trusted machine with the maintainer's release key.
Verify the fingerprint independently and make the public key available to users.

```bash
gpg --armor --detach-sign --output SHA256SUMS.asc SHA256SUMS
gpg --verify SHA256SUMS.asc SHA256SUMS
sha256sum --strict -c SHA256SUMS
```

Create a draft GitHub Release pointing at the exact tested commit.
Use the reviewed notes and attach both binaries, source archive, dependency
sources or compliant source access information, `BUILD.txt`, `RELEASE-NOTES.md`,
`SHA256SUMS` and `SHA256SUMS.asc`. Check the downloads and signature before
publishing. Rebuild and re-sign if any asset changes.
