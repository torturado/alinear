# Alinear

![A horizontal guide on the right edge of one screen lined up with the crosshair on a lower screen](share/alignment.png)

Align Linux monitors by eye. Move the pointer along a screen edge until the guide lines up with the crosshair on the other display. Alinear calculates the offset so the pointer crosses the seam at that height or width.

## Use

1. Select the monitor to move in the diagram. Clicking the reference monitor swaps their roles.
2. Choose **Align**. On the reference monitor, move the pointer into the edge facing the selected monitor.
3. Line up the turquoise guide with the blue crosshair across the physical gap. Click the edge to preview the layout.
4. Choose **Apply** and try crossing the seam. Within 15 seconds, choose **Keep** for this session or **Save permanently** for future logins. Choosing **Revert**, closing the confirmation window or letting the timer expire restores the previous positions.

If the monitors are already aligned, choose **Save permanently** in the main window to save their current positions.

For different pixel densities the crossing is exact at the chosen point. Matching every point would also require adjusting the display scales.

| Key | Action |
| --- | --- |
| Tab / Shift+Tab | Navigate controls or cycle through the four edges |
| Space | Activate the focused control or accept the guide |
| Arrows | Move the guide one desktop pixel |
| Shift + arrows | Move ten pixels |
| Enter | Continue to the next step |
| Ctrl+S | Save the current positions permanently |
| Esc | Cancel the guide, discard a preview or revert |
| ? / Q | Show shortcuts / quit |

## Restoring saved positions

On Omarchy with monitor panel settings enabled, Alinear updates the positions in `$XDG_STATE_HOME/omarchy/monitors/settings` (normally `~/.local/state/omarchy/monitors/settings`). Omarchy reapplies them at login, on configuration reload and when a display reconnects. Existing resolution, scale and rotation settings are preserved.

On other supported desktops, Alinear saves the layout in `$XDG_CONFIG_HOME/autostart/alinear-layout.desktop` (normally `~/.config/autostart/alinear-layout.desktop`). Install `alinear` on your session's PATH before saving. At login, `alinear --restore` waits up to ten seconds for the same monitors, connectors and logical sizes. If your session skips XDG autostart, add `alinear --restore` to your compositor's startup commands.

## Linux desktops

- **Wayland** needs `wlr-output-management` and `wlr-layer-shell`, available on Hyprland and Sway. The standard GNOME and KDE Plasma Wayland sessions use other display configuration APIs and are unsupported.
- **X11** needs RandR and the `xrandr` executable. Use the native Qt Wayland backend for Wayland sessions.
- Use an extended desktop with two or more active monitors. Rotation and fractional scaling are reflected in the desktop coordinates. Alinear moves one monitor at a time, rejects overlaps and checks that connected monitors remain reachable. On X11 it translates the entire arrangement as needed to keep the framebuffer origin at zero.

## Build and install

Use a C++17 compiler, CMake 3.21+, pkg-config, Wayland development files and scanner, LayerShellQt 6.6+, and Qt 6.8+ with Quick, Quick Controls, Network, Wayland Client and SVG support.

Arch Linux and Omarchy packages are `base-devel cmake qt6-base qt6-declarative qt6-wayland qt6-svg wayland layer-shell-qt`. Add `xorg-xrandr` for X11.

Build and run from the repository root.

```sh
bin/build
./build/alinear
```

Install for the current user to add **Alinear** to your application launcher.

```sh
cmake --install build --prefix ~/.local
```

Make sure `~/.local/bin` is on your desktop session's PATH.

## Contributing

Run `bin/build` and exercise the changed flow on your desktop. For layout changes, check both a side-by-side pair and a stacked pair, including cancellation and automatic rollback. The GitHub Actions build renders the main window offscreen. Display changes require a compositor or X server with multiple outputs.

The UI follows the system locale or Omarchy's language setting. Translation catalogs live in [src/i18n](src/i18n).

## License

[MIT](LICENSE). The [Wayland protocol definition](src/wlr-output-management-unstable-v1.xml) comes from [wlr-protocols](https://github.com/swaywm/wlr-protocols) and carries its own permission notice.
