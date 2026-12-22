# Desktop workbenches

The application scans the trusted `workbenches` directory beside the executable.
With `BIOVASCULAR_BUILD_MFEM=ON`, building BioVascular also builds
`workbenches/Multiphysics.dll` on Windows. Deploy the plugin with its runtime
dependencies. Without a plugin the mesh editor remains available. Remove stale
plugins when reusing an output directory for a mesh-only build.

## Adding a workbench

1. Implement `WorkbenchPlugin` from `app/Workbench.h` in a Qt MODULE target
   with AUTOMOC. Use the IID and Qt macros shown in `app/MultiphysicsPlugin.cpp`.
   Build against the same C++ ABI, runtime, Qt and VTK as the host. Change the
   IID for incompatible interface changes.
2. Return a new workbench for each window. Append pages to the supplied tabs
   and retain the indices returned by `addTab`. The mesh page is first.
   The host owns the tabs, their widgets, the mesh and the renderer.
3. Use `meshReplaced` to reset state on document replacement. Its flag identifies
   the built-in tube sample. Use `meshEdited` to invalidate cached results on
   edits, undo and redo. Use `replaceGeometry` for plugin-generated meshes and
   check its return value in case the user cancels replacement.
4. Every workbench receives page changes. Hide inactive actors and stop playback
   when leaving a results page. Return true only when replacing the host model.
   Detach actors in the workbench destructor while the renderer is alive.

Qt shares the plugin factory across windows. Keep document state in the
workbench instance. Plugins stay loaded until process exit. Restart the
application after replacing a plugin.
