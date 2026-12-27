# Contributing to Verna Studio

Thanks for helping! Contributions arrive as pull requests on GitHub
(Dev-Krisu/verna). Small fixes and translations are welcome too.

## Reporting bugs

Open a GitHub issue and include:

- what you did, step by step, and what happened instead;
- the exact commit/branch you built (`git log -1 --oneline`);
- the log output from the `verna` run, if the program crashed or froze.

For load/perf problems, the synthetic projects in
[tests/synthetic](tests/synthetic/README.md) help reproduce them.

## Building and testing

Follow [docs/build.md](docs/build.md). In GitHub Codespaces (or the
devcontainer) everything is one command:

```bash
verna                      # build changed code, install, start
verna test                 # run all tests
verna test clipadjustmentstest   # run one test
```

Please run the relevant tests before opening a pull request, and describe
what you tested manually (short code checks are fine; nobody expects a full
rebuild in every sandbox).

## Code guidelines

- Follow the existing style; `.clang-format` is at the repository root.
- Add unit tests for model logic in `tests/` when you change behavior.
- Document unclear parts (for example what a mutex is locking).
- One topic per pull request; keep unrelated reformatting out of the diff.
- New user-visible strings need a Polish translation in
  `po/pl/verna.po` in the same change. Use the i18n functions
  (`i18n()`, `i18nc()`, ...) — see [docs/build.md](docs/build.md#translating-verna-studio)
  and Locale handling in [docs/coding.md](docs/coding.md).

## Documentation

Documentation lives in `docs/` and is written in English. When you change
behavior, update the matching page ([user guide](docs/user-guide.md) for
user-visible changes) and keep links working.

## License and authors

Verna Studio is GPL-3.0 (see [COPYING](COPYING)) and based on Kdenlive.
By contributing you agree to license your work under the same license.
New files should carry SPDX headers like the existing ones, and please add
your name to the "Verna Studio authors" section of [AUTHORS](AUTHORS).
