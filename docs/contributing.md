# Contributing (developer notes)

See [../CONTRIBUTING.md](../CONTRIBUTING.md) for how to contribute to
Verna Studio: GitHub pull requests, building with `verna` in the
devcontainer/Codespaces, tests, translations and documentation.

## Coding guidelines

* Use the existing code style (`.clang-format` at the repository root)
* Write unit tests for model logic (`tests/`)
* Document unclear parts (e.g. what a QMutex is locking)

## Branching and releases

Work on a feature branch and open a pull request against `main`. One topic
per pull request, with a short summary of what changed and how it was
tested.

Verna Studio does not follow the KDE release schedule of upstream Kdenlive.
Releases are published from GitHub as tags with release notes that describe
the changes since the previous release.

For the history of upstream Kdenlive's process (GitLab merge requests, KDE
release schedule, `release/*` branches), see the upstream project at
<https://kdenlive.org>.
