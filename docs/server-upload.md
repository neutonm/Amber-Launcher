# Server upload

## Launcher

1. Increment `BUILD_NUMBER` in `include/version.h` and commit it with the release changes. The build uses Git HEAD.
2. Run from the repository root. If the release ZIPs already exist, run only the second command.

   ```sh
   ./tools/build-release.sh
   ./tools/pack-launcher.sh
   ```

3. Upload the **contents** of `release/Launcher/` directly to `https://mightandmagicmod.com/updater/`. Preserve paths and filename case. Keep existing server directories.
4. Upload **`al_manifest.json` last**. Check that an older launcher updates once, restarts and reports no further launcher update.

The packer takes binaries from the release ZIPs and tracked files from the same Git revision. Keep the ZIPs and installer separate for public downloads.

## Other updates

Upload only changed packages. Send each manifest last.

| Local files | Server directory |
|---|---|
| Files listed in `release/Games/<id>/<id>_manifest.json` from the game source, plus that manifest | `/updater/Games/<id>/` |
| `release/mod-downloads/Mods/<id>/` contents | `/updater/Mods/<id>/` |
| `release/Localisation/<package>/` contents | `/updater/Localisation/<package>/` |

For games, run `./tools/generate_game_manifest.sh <clean-source-dir> <manifest-path>` from the repository root. Keep the previous manifest to increment its build. Review `release-files.txt` first. Without it, the generator includes all non-hidden game files.
