// The engine's surface entries for a surface without an alpha cutoff (QUENCH_SOLID_SURFACE). In its early pass
// (surface_gbuffer_fs) the engine tests the cutoff even so. A shader that may discard a pixel has to run for every layer
// that lies behind another one, as the GPU cannot leave out what is hidden: from the wheel of Squall 33 the water on the
// outside of her was worked out behind her own walls, 4 ms of a frame. So the test is taken out there. A surface that
// discards by itself (QUENCH_SURFACE_CUT) includes the engine's file.
#if !defined(QUENCH_SOLID_SURFACE) || defined(QUENCH_SURFACE_CUT)
#error "SolidEntries.hlsli is for surfaces that never discard"
#endif
#if defined(QUENCH_ENTRY_surface_gbuffer_fs)
#define discard
#endif
#include "quench/SurfaceEntries.hlsli"
#undef discard
