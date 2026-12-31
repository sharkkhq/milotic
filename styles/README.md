# Vendored Default Style (`styles/system.css`)

`styles/system.css` is a **vendored release artifact** built from the independent
[Jirachi](https://github.com/sharkkhq/jirachi) design system repository.
Do not edit `styles/system.css` directly in Milotic; make design changes in
`sharkkhq/jirachi`, build a versioned release (`python3 scripts/build.py`), and
vendor it here.

## Updating the Embedded Release

1. Build and verify the release in `jirachi`:
   ```sh
   python3 /path/to/jirachi/scripts/build.py --check
   ```
2. Vendor the pinned artifact into Milotic:
   ```sh
   tools/vendor-style.sh /path/to/jirachi/dist/jirachi-<version>
   ```
3. Verify the build, C API tests, and frame baselines:
   ```sh
   make lib test verify-baseline
   ```
   - For pure extraction or non-visual updates, `verify-baseline` must report
     exact 100% frame matches.
   - For intentional visual changes in a newer Jirachi release, inspect the
     diff with `make compare-styles` (or `build/style_fidelity --fonts <glyf> --icons assets/core_icons.vpk --css <path> --compare fidelity/baselines/pantheon-default.json`), review PPM captures, and
     update `fidelity/baselines/pantheon-default.json` in the same commit with
     a reference to the Jirachi release notes.

## Rolling Back

Because Milotic vendors the exact compiled artifact (`styles/system.css`,
`styles/JIRACHI_MANIFEST.json`, `styles/JIRACHI_NOTICE`) with no submodules or
build-time fetches, rollback is a standard Git revert or re-vendoring of the
prior release directory:

```sh
git checkout <previous-commit> -- styles/system.css styles/JIRACHI_MANIFEST.json styles/JIRACHI_NOTICE
make lib test verify-baseline
```
