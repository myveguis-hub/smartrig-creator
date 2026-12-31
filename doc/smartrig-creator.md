# SmartRig Creator — native rigging prototype

This branch is based on Firestorm 7.2.3. The new Build > SmartRig Creator panel transfers weights from an authorized, locally supplied weighted devkit DAE to an aligned triangulated Z-up, meter-scale garment DAE. It does not call Blender. It uses nearest-triangle barycentric transfer, optional topology-aware leg isolation, normalized four-influence weights and copies the reference skeleton/bind information. The original geometry, materials and UVs are retained; the original file is not modified. The exporter refuses an existing output filename. Local Mesh is a separate manual preview step.

## Local development results
Kupra test: 78,591 reference vertices; 26,447 garment vertices; 7,439 left and 7,373 right classified vertices; zero opposite-side leg influences among those classified, four influences maximum, normalization error < 1.4e-10. Original geometry, material and effect XML data preserved. Private devkits and test garments are not included.

## Not yet implemented or verified
Full viewer Windows build and in-world testing; shape/pose sweep using actual avatar skinning matrices; collision diagnostics and constrained iterative correction; torso/bust/seat/axilla/elbow preservation; combined body + feet/head reference; automated calibration recognition; direct Local Mesh loading; support for arbitrary DAE transforms/multiple geometries; packaging/branding and Third Party Viewer compliance review. Do not treat this as production-ready. No private devkit or garment is distributed. Only use authorized local assets.

The fork remains under the upstream license; new native files are LGPL-2.1-only. The upstream project and branding are not our own.