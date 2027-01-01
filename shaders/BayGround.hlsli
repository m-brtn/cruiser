#ifndef BAY_GROUND_HLSLI
#define BAY_GROUND_HLSLI

// The ground of the island around the great bay, shared by its surface (bay.hlsl) and by what rays see of it
// (coast_hit.hlsl). Maps over the whole survey, world xz:
//   0: xy the slope (x and z of the normal), z the open share of the sky, w how much of the ground crowns cover
//   1: rock, sand, green share of the grass, seagrass and reef
//   2: trees, shrubs, the light of the lamps at night (BayLamps.hlsli), the sun past the mountains
//   3: fine patterns around one half: turf, rock, gravel, leaves
// params[0]: xy the survey's north-west corner, z one over its side (1/m), w the water's level (m).

float2 bayUV(float2 xz) { return (xz - quenchMaterial.params[0].xy) * quenchMaterial.params[0].z; }

// Dry guinea and hurricane grass from bleached to brown, and the green of moist hollows.
float3 bayGrass(float green, float tone) {
    const float3 straw = lerp(float3(0.225, 0.150, 0.068), float3(0.395, 0.300, 0.142), tone);
    const float3 fresh = lerp(float3(0.066, 0.088, 0.027), float3(0.150, 0.172, 0.052), tone);
    return lerp(straw, fresh, green);
}
float3 baySoil(float tone) { return lerp(float3(0.105, 0.061, 0.034), float3(0.235, 0.148, 0.086), tone); }
// The hue of the catalogue's stones (Weathered rock).
float3 bayRock(float tone) { return lerp(float3(0.086, 0.065, 0.041), float3(0.408, 0.334, 0.226), tone); }
float3 bayLeaves(float tone) { return lerp(float3(0.018, 0.031, 0.011), float3(0.062, 0.088, 0.028), tone); }
float3 baySand(float tone) { return lerp(float3(0.52, 0.425, 0.292), float3(0.70, 0.602, 0.448), tone); }

#endif
