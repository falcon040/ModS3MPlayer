# Release 1.4.1 — publication checklist

This package is a local release candidate, not an assertion of legal clearance or a native Windows build. The source baseline is the local 1.4.0 Audio Engine Infos snapshot plus the FFT long-run fix. This maintenance release adds startup configuration loading and playlist-source restoration. No replay engines or audio processing algorithms are changed.

## Before any public source push

- [ ] Resolve the existing `docs/license-review-draft.md` findings, notably Ootake PSG's conflicting notice, UADE player/score and backup binary rights, SC68 embedded replayers and corresponding source, legacy code provenance and linked-library license compatibility/relinking requirements. Confirm the original project licensing with the rights holders. The README's GPL-2.0-or-later statement is not a substitute for these checks.
- [ ] Review all embedded resources, screenshots, music fixtures and the existing `release-assets/ModS3MPlayer-Example-Songs.zip`. The archive is preserved locally in this package, not newly cleared. Do not commit any material lacking redistribution permission to a public repository. Existing tracked files need explicit removal if not cleared; `.gitignore` is insufficient.
- [ ] Check the exact source changes and the repository's existing branches/tags. Retain the `.git` directory of the existing clone; do not initialize a replacement history or force-push.

## Technical release validation

- [x] Header version 1.4.1 / Windows file version 1.4.1.0; two retained 1.4.0 technical references; version-specific release notes and changelog.
- [ ] Native Visual Studio 2022 Release x86 and x64 rebuild; verify executable version, startup with valid/missing/invalid portable config, playlist restoration from folder/ZIP sources and command-line precedence, both output formats, FFT long-duration recovery and playback. Smoke-test SC68, Frodo and UADE (including Astaroth, all six render rates, Blackman/SoXR, scopes and fallback). Check actual CPU load and DLL dependencies. Check Debug configurations as appropriate.
- [ ] Confirm package contents, license notices and corresponding source/relinking material, SHA256 checksums and test the ZIPs on Windows.

## GitHub (after clearance)

Use the existing `falcon040/ModS3MPlayer` clone. Copy the project contents into the clone, including `.github`, but retain `.git`. Review `git status`, `git diff` and staged changes before committing. Do not blindly publish unreviewed content or overwrite local changes.

In repository Settings → Secrets and variables → Actions → Variables, set `RELEASE_REDISTRIBUTION_APPROVED` to `true` only once redistribution is cleared. The tag release workflow refuses to build release assets otherwise. Set `RELEASE_EXAMPLE_SONGS_APPROVED` to `true` only if the optional example archive is separately cleared. It is not attached by default. This workflow guard does not prevent a public source push or ordinary branch CI: rights must be resolved first.

After successful native tests and approval, commit the reviewed changes on the release branch (normally `main`), ensure the version is unused, and create/push the annotated tag:

```sh
git status --short
git diff --cached --stat
git commit -m "Release 1.4.1"
git push origin main
git tag -a v1.4.1 -m "ModS3MPlayer 1.4.1"
git push origin v1.4.1
```

The existing Windows Release workflow builds both architectures, verifies the executable product version, packages portable ZIPs with original notice files, attaches both PDFs and checksums, and creates a **draft** release. Review its assets and text, confirm corresponding source and licensing obligations are satisfied, then publish manually. Never move an existing published tag. No remote operations were performed during preparation.
