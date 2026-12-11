# 3D Model Importer (Geode mod for Geometry Dash)

Imports `.obj` / `.stl` files and renders them in a popup, either as **wireframe lines only** or as shaded faces, with an **angle panel** (X/Y/Z degrees) that re-renders the model at the angle you type.

## Build

1. Install the Geode SDK and CLI: https://docs.geode-sdk.org/getting-started/
2. Set the `GEODE_SDK` environment variable.
3. From this folder:

```
geode build
```

The `.geode` file is created in `build/`. Put it in your Geode `mods` folder (or run `geode install`).

No local toolchain? Push this folder to a GitHub repo; `.github/workflows/build.yml` builds it for all platforms.

## Use

Click the green **3D** button on the main menu, then **Pick** (or paste a path) and **Import**.
Change `yourname` in `mod.json` (`id` and `developer`) before publishing.

## Notes

- Models are auto-centered and scaled to fit the preview.
- Many models (e.g. from Blender) are Z-up; set X to `-90` to stand them upright.
- Settings (line color, thickness, default wireframe) are in the mod's settings page.
