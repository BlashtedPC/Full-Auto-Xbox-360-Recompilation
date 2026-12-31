Full Auto changes to ReXGlue SDK 0.16.0 (the Xenos renderer, rexgpu-xenos-d3d12.dll and rexgpu-xenos-vulkan.dll; controller input, rexhid-sdl3.dll; audio, rexapu-sdl3.dll; the engine's own achievement popup, rexui.dll).
Copy the src folder over an SDK 0.16.0 source tree (see source-snapshots.json), then build the rexgpu-xenos-d3d12 and rexgpu-xenos-vulkan targets.
The released D3D12 module is also built with ThinLTO and a Clang execution profile; both only affect speed.
These files replace the ones of the same name in the SDK and in the older overlays.
