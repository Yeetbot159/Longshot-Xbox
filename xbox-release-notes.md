# Longshot for Xbox

Native Ocarina of Time on the Xbox Series S, built on the console from your own game copy.

## Install

You need an Xbox Series S in **Developer Mode**, your own copy of the game (`.nup` for program
`0400486024DEC000`, update `v131072`, build `e0f3ccfa`), and a USB drive.

1. Put the console in Developer Mode (the **Dev Mode Activation** app).
2. Install `LongshotXbox.cer` (double-tap → **Local Machine**), then install `Longshot.msix`.
3. Put the game `.nup` on a USB drive, plug it in, and grant the app access when asked.
4. Launch **Longshot**, point it at the game, and start the build. The first build recompiles the
   game's code on the console and takes a while.
5. The game launches when the build finishes; saves stay on the console.

The full guide is at `docs/user/xbox-install.md`. You must use your own copy of the game; this release
contains no game files, keys or executables, and never share the files the build creates.

## Assets

- `Longshot.msix` — the app package.
- `LongshotXbox.cer` — the signing certificate.

## Notes

- The on-device build needs the `xbox-lift-fix/a64_lift.py` patch (already applied) or it can stop with
  a `MemoryError` in `lift.py` — the patch spills the lifted function table to disk so the console's
  memory budget is not exceeded.
