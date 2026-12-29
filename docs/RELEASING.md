# GitHub setup and releases

## Update the existing repository

The intended repository is [GodOfWarRagnarok-NativeCamera](https://github.com/JoinedSenses/GodOfWarRagnarok-NativeCamera).
Create a branch in your existing clone, replace its old source tree with the
contents of this archive (including hidden .github files), and preserve the
existing .git directory. Remove files that are not part of this source tree, including any old
Dependabot configuration if it still exists. Then review the full diff:

```sh
git switch -c standalone-camera
git add -A
git diff --cached --stat
git diff --cached
git commit -m "Prepare standalone NativeCamera release"
git push -u origin standalone-camera
```

Open a pull request to main. The PR builds and tests without publishing;
merging it builds and tests the resulting commit without publishing. Do not include local
build products, game files or personal settings.

## Automated workflow

`.github/workflows/build-release.yml` runs on GitHub-hosted Windows 2022
with VS 2022 and x64 MSVC. It configures CMake, downloads the pinned
dependency, builds Release, runs game-independent CTest checks, and
packages both the binary and corresponding source.

| Event | Outcome if build/tests pass |
| --- | --- |
| Push to main | Build artifact only |
| Push new annotated or lightweight version tag `v1.0.0` | Stable release |
| Push pre-release tag `v1.1.0-beta.1` | No workflow run |
| PR targeting main | Build artifact only |
| Manual workflow dispatch | Build artifact only |

Each main push builds its final commit (not each intermediate commit in
a multi-commit push). Failed builds/tests stop publishing. Only a new tag
matching `vMAJOR.MINOR.PATCH` publishes a release. A rerun leaves an
existing release unchanged; if a prior attempt left an incomplete release,
review it manually before removing and rerunning. The automatic GitHub
token creates the releases, so no PAT or custom secret is required.
The release job alone requests contents: write. If your organization
blocks it, ask an administrator to allow the workflow to publish releases.

## Publish a version

After actually testing a build in-game, tag the chosen commit with the next
unused version number. Replace the example version with your intended version.

```sh
git switch main
git pull --ff-only
git tag -a v1.2.3 -m "NativeCamera v1.2.3"
git push origin v1.2.3
```

You can also push a locally committed change and its new tag together with
`git push origin main v1.2.3`. Both refs can trigger builds, but only the tag
build publishes a release. The workflow does not automatically increment
versions or validate their ordering.

Use new version tags rather than moving published tags. In the GitHub
Actions tab, open the run to see the build/test/package steps. On success,
the release appears under Releases with:

- `GoWR-NativeCamera-win64.zip`: ASI, loader config, install guide, GPL license,
  MinHook license, and build commit.
- `GoWR-NativeCamera-source.zip`: matching Git source, build scripts, GPL license,
  and full pinned MinHook source for rebuilding without the fetch.
- `SHA256SUMS.txt`: SHA-256 for both ZIPs.

GitHub also generates source snapshots from the tag; use the supplied
corresponding-source ZIP for the bundled dependency. Downloadable release
assets remain available independently of the 14-day Actions artifacts.
Previously published pre-releases are not removed by the workflow.
Never place game files in release assets.

Recommended: protect main with PR review and required CI checks when
collaborating with other maintainers. The workflow builds and checks PRs
without granting them release permission.

## Dependency update PRs

The workflow pins the official action commits corresponding to checkout
v7.0.1, upload-artifact v7.0.2, and download-artifact v8.0.2 (same previously verified action pins). No .github/dependabot.yml
is included, so the scheduled Dependabot version-update PRs are not
configured. If your account/organization separately enables automatic
security-update PRs, manage that repository setting independently;
security alerts can remain enabled. Review dependency updates manually
and refresh the pinned commit SHA when needed.

## Useful documentation

- [GitHub Actions workflow syntax](https://docs.github.com/actions/writing-workflows/workflow-syntax-for-github-actions)
- [GitHub CLI release create](https://cli.github.com/manual/gh_release_create)
- [Windows 2022 runner software](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md)
