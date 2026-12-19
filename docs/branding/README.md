# JAC branding

The approved design presentation is `jac-logo-presentation.png`. The production icon in `assets/icons/jac-icon.svg` is a vector recreation of the approved concept, with navy (#0E1B2A), turquoise (#00D7B5), and white lettering. PNG variants are rendered from the SVG. The artwork has no version number.

## Linux launcher

From the repository root:

```sh
make -C consoles/Linux
bash consoles/Linux/assets/install-launcher.sh
```

This installs icons and a desktop entry for the current user, without sudo. The desktop entry uses the current repository executable by absolute path and matches the existing GTK application ID `org.jac.console`. Rerun the installer if the repository moves. The launcher should appear in GNOME's Applications search; it does not change the generic file-manager icon on the ELF binary itself.

The launcher template and installer are in `consoles/Linux/assets/`. No existing source files are replaced.


## Android launcher

From Phase 6 Android update 08, the manifest references the adaptive JAC
launcher icon. Its fallback is the original 512-pixel PNG, unchanged.
The foreground is a centered 68 dp equivalent of the original artwork
on a transparent 108 dp equivalent layer; the adaptive background uses
the original navy #0E1B2A. The Android launcher applies its own icon
shape. The icon remains version-independent and requires no new
third-party assets or libraries.
