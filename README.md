# SmartRig Creator

**Independent Second Life creator-viewer prototype.** Based on Firestorm 7.2.3; not an official Firestorm or Linden Lab release. Built for local, Blender-independent garment rigging.

## Current development build

- Build > SmartRig Creator: choose a weighted authorized devkit DAE, optionally another mesh from the same skeleton (feet/head), and the aligned garment DAE.
- Native C++ engine; topology-aware left/right leg isolation; four normalized influences; preserve position, topology, UV and materials.
- Optional current-own-avatar pose/shape samples; conservative experimental correction based on relative clearance, not guaranteed collision elimination.
- Local Mesh preview explicitly separate. Original files are never modified.
- Windows build and in-world testing are pending. Do not install older unisolated CI artifacts or use them as a production viewer.

[Development notes](doc/smartrig-creator.md) · [Windows build status](https://github.com/myveguis-hub/smartrig-creator/actions)

Private devkits and garments are intentionally excluded: supply authorized local reference assets. The source remains available under the upstream LGPL license. See [upstream README](README.upstream.md), [LICENSE](LICENSE), and [Firestorm project](https://github.com/FirestormViewer/phoenix-firestorm). The inherited UI and icons remain provisional. Distribution is pending license/brand and Third Party Viewer compliance review.
