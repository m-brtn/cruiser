// The demo's plants (sections/WeatherSection.cpp): grass, bushes and trees that sway in the weather's wind
// (quench/Wind.hlsli), lit by the engine's standard shading. InstanceDesc::custom: x the plant's height (m), y its
// stiffness, z its leaves' flutter (m), w 1 for a patch of grass (each blade turns about the ground below it), 0 for
// one plant, [-1.75,-0.75] for palms and [-3,-2] for hardwoods.
// Palms and catalog groves (-0.375) use custom.yz for the filtered stem
// angle in radians and crown wind speed in m/s.
// Static horizon trees use -0.125 and share their island coverage.
// Hardwoods use custom.z for the horizontal speed sampled once per tree.

#define QUENCH_SURFACE_BACKLIGHT quenchMaterial.params[0].x
#include "quench/Surface.hlsli"
#include "quench/Wind.hlsli"
#include "TreeSway.hlsli"

void plantSway(inout QuenchVertexIn v, InstanceData instance) {
    // Submerged runners. A long surge crosses several tufts together.
    // The local X axis follows the current. UV.y is distance along each
    // blade, so even a curled tip can move while the foot stays fixed.
    if (instance.custom.w == -0.625) {
        const float t = quenchFrame.windTime.x;
        const float u = saturate(v.uv.y);
        const float2 root = mul(instance.model, float4(0,0,0,1)).xz;
        // A slow surge travels through the bed. The shorter returning
        // wave reaches the middle of a blade well before the curled tip.
        const float2 p = v.position.xz;
        const float eddy = sin(dot(root, float2(2.74, 3.13)));
        const float wave = dot(root, float2(.94, -.69)) - 1.94*t + .63*eddy;
        const float leaf = dot(p, float2(3.2, -2.7));
        const float strength = .82 + .18*sin(.77*t + dot(root, float2(.51, .84)));
        const float surge = wave + 1.42*u + .52*leaf;
        const float roll = 4.82*u - 2.67*t + dot(root, float2(-1.07, .83)) + leaf;
        const float2 drift = float2(.065*sin(surge) + .032*sin(roll),
                                    .033*cos(roll + .57*eddy) + .018*cos(surge));
        // Height favours the longer leaves without freezing a downward
        // pointing tip. Shorten the vertical chord as the leaf bends.
        const float weight = strength * u * (.48 + .52*saturate(v.position.y * 6.4));
        const float2 offset = weight * drift;
        v.position.xz += offset;
        v.position.y -= min(.25*v.position.y, dot(offset,offset) / max(.09, 2*v.position.y));
        const float2 slope = float2(.0923*cos(surge) + .1542*cos(roll),
                                    -.1591*sin(roll + .57*eddy) - .0256*sin(surge));
        v.normal.y -= dot(v.normal.xz, drift + u*slope) * (4.4*strength);
        v.normal = normalize(v.normal);
        return;
    }
    // Potted plants use custom.rgb for corolla colour.
    if (instance.custom.w == -0.25) {
        quenchWindSwayAbout(v.position, v.normal, instance, float3(0,0,0), 0.47, 5.2, 0.0);
        return;
    }
    // A slope batch stores the root elevation of each blade in UV.y.
    const float baseHeight = instance.custom.w > 1.5 ? v.uv.y : 0.0;
    const float3 root = instance.custom.w > 0.5 ? float3(v.position.x, baseHeight, v.position.z) : float3(0.0, 0.0, 0.0);
    if (instance.custom.w == -0.125) return; // Static horizon trees.
    // Catalog meshes already have their final rest pose, pigment and UVs.
    const bool grove = instance.custom.w == -0.375;
    const bool palm = instance.custom.w < -0.5 && instance.custom.w > -1.9;
    if (quenchFrame.windSpeed.x <= 0.0) return;
    // A blending cay uses the stem speed slot for screen coverage.
    if ((palm || grove) && instance.custom.y < 0.0) return;
    [branch] if ((palm || grove) && instance.custom.y == 0.0 && instance.custom.z == 0.0) return;
    if (!grove && !palm && instance.custom.w > -2.0) {
        quenchWindSwayAbout(v.position, v.normal, instance, root, instance.custom.x, instance.custom.y, instance.custom.z);
        return;
    }
    treeSway(v, instance, palm || grove);
}

// A cutout stores the coordinates on each individual blade in RG.
// Sample the scan through its own gradients, retaining the cutout's holes.
#if defined(QUENCH_STAGE_FRAGMENT)
#include "IslandShade.hlsli"
#if !QUENCH_SURFACE_HIT
void foliageCut(inout QuenchSurfaceInput i) {
    const float cayLevel = quenchMaterial.params[3].x;
    if (abs(cayLevel) > 0.5) {
        cayCoverage(i, i.custom.w == -0.125);
        treeCoverage(i, cayLevel);
    }
}
#define QUENCH_SURFACE_CUT(i) foliageCut(i)
#endif
QuenchSurface foliage(QuenchSurfaceInput i) {
#if !QUENCH_SURFACE_HIT
    foliageCut(i);
#endif
    const bool trunk = quenchMaterial.params[0].z > 1.5;
    if (trunk) i.uv.y *= 0.65;
    // Strand Key uses upward canopy normals. Undo the two-sided flip
    // before wetness and shadow offsets are evaluated, including on cards.
    const float strand = quenchMaterial.params[3].y;
    if (strand > 0.5) i.normal.y = abs(i.normal.y);
    QuenchSurface s = quenchStandardSurface(i);
    if (i.custom.w == -0.625) {
        s.normal = normalize(float3(s.normal.x,abs(s.normal.y)+0.48,s.normal.z));
        s.emissive += 0.32 * quenchFrame.skyAmbient.rgb * s.albedo;
        return s;
    }
    if (strand > 0.5) {
        s.backlightTint = float3(1.38,1.19,0.82);
        if (strand < 1.5) {
            // Saltwind's solid leaves run edge-to-edge across U, root
            // to tip along V. Stems and petals have constant zero UVs.
            const float across = 2.0*i.uv.x-1.0;
            const float footprint = fwidth(across);
            const float detail = smoothstep(0.0,0.10,i.uv.y) * (1.0-smoothstep(0.25,1.0,footprint));
            const float rib = 1.0-smoothstep(0.015,0.10+footprint,abs(across));
            s.albedo *= 1.0 + detail*(0.14*rib - 0.09*across*across + 0.045*across);
        }
        return s;
    }
    if (i.custom.w > 1.1) s.normal.y = abs(s.normal.y);
    if (quenchMaterial.params[0].y > 2.5 && i.uv.x < -0.5) {
        // The hibiscus of Serein Baths. Fade its radial veins at distance.
        if (i.uv.x > -3.5) s.albedo *= i.custom.rgb;
        if (i.uv.x > -2.75) {
            const float along = i.uv.y;
            const float rib = (i.uv.x+1.6)*4.5;
            const float width = fwidth(rib);
            const float vein = (1.0-smoothstep(0.0,0.14+width,abs(frac(rib+0.5)-0.5)))*
                               (1.0-smoothstep(0.24,0.77,width))*smoothstep(0.12,0.35,along);
            s.albedo *= 1.0-0.21*vein;
            s.albedo = lerp(s.albedo,1.0,0.038*smoothstep(0.78,1.0,along));
            s.roughness = i.front ? 0.69 : 0.78;
            s.emissive += s.albedo*quenchFrame.skyAmbient.rgb*0.16;
        }
    } else if (trunk) {
        const float3 bark = quenchTexture0.Sample(quenchSampler0,i.uv).rgb;
        const float3 arm = quenchTexture1.Sample(quenchSampler1,i.uv).rgb;
        s.albedo = bark * (0.45+2.35*i.color.rgb);
        s.roughness = 0.38+0.58*arm.g;
        s.occlusion *= 0.54+0.46*arm.r;
    } else if (quenchMaterial.params[0].z > 0.5) {
        if (i.custom.w <= -2.0 && i.uv.x < -1.5) {
            // Blend bark and relief across the crotch without a polar seam.
            const float3 p = float3(i.uv.x, i.world.y, i.uv.y) * float3(1.81,1.18,1.81);
            float3 w = i.normal * i.normal;
            w *= w*w;
            w /= w.x+w.y+w.z;
            float3 bark = w.x * quenchTexture0.Sample(quenchSampler0,p.zy).rgb
                        + w.y * quenchTexture0.Sample(quenchSampler0,p.xz).rgb
                        + w.z * quenchTexture0.Sample(quenchSampler0,p.xy).rgb;
            float2 x = quenchTexture2.Sample(quenchSampler2,p.zy).rg-0.5;
            float2 y = quenchTexture2.Sample(quenchSampler2,p.xz).rg-0.5;
            float2 z = quenchTexture2.Sample(quenchSampler2,p.xy).rg-0.5;
            float3 tilt = float3(z.x*w.z+y.x*w.y,-x.y*w.x-z.y*w.z,x.x*w.x-y.y*w.y);
            s.normal = normalize(i.normal + (tilt-i.normal*dot(tilt,i.normal))*1.36);
            const float2 cambium = (p.xz+float2(0.41,-0.73)*p.y)*3.81;
            const float3 crust = quenchTexture0.Sample(quenchSampler0,cambium).rgb;
            s.albedo = bark * i.color.rgb * (0.54+1.04*crust);
        }
        const float grain = valueNoise(float2(dot(i.normal.xz,float2(21.6,-32.4)),i.world.y*8.0));
        s.albedo *= 0.79+0.42*grain;
    } else if (quenchMaterial.params[0].w > 0.5 && quenchHasTexture(1)) {
        const bool individual = abs(quenchMaterial.params[0].y) > 1.5;
        const bool broad = quenchMaterial.params[0].y > 0.5;
        const bool fan = quenchMaterial.params[0].y < -0.5;
        const float3 mask = quenchTexture0.Sample(quenchSampler0,i.uv).rgb;
        const float2 blade = individual ? i.uv : fan ? float2(saturate((i.uv.y-0.43)/0.57),i.uv.x+2.0) : mask.rg;
        // First Pachira print in Serein Baths. Stay inside its tapered edge.
        const float2 axis = float2(-43.5,-163.5)/500.0;
        const float across = (blade.y-0.5)*4.0*blade.x*(1.0-blade.x);
        const float2 print = float2(143,188)/500.0+axis*(0.08+0.84*blade.x)+float2(-axis.y,axis.x)*across*0.19;
        const float2 uv = broad ? print : blade;
        const float3 colour = quenchTexture1.Sample(quenchSampler1,uv).rgb;
        const float3 relief = quenchTexture2.Sample(quenchSampler2,uv).rgb;
        const float detail = 1.0-smoothstep(0.14,0.65,length(fwidth(blade)));
        const float3 neutral = broad ? float3(0.051,0.105,0.021) : float3(0.099,0.153,0.024);
        const float3 pigment = clamp(colour/neutral,0.31,1.89);
        const float3 tone = lerp(float3(1,1,1),pigment,detail*(broad ? 0.52 : 0.68));
        const float light = individual ? 1.0 : broad ? mask.b*mask.b*2.69 : (fan ? 0.96 : mask.b*mask.b);
        s.albedo = i.color.rgb * quenchMaterial.baseColor.rgb * light * tone;
        // The tangent follows a hardwood leaf, but crosses the frond or fan. Bend each
        // blade across its own midrib. Opposite faces share the same physical folds.
        const float edge = abs(2.0*blade.y-1.0);
        const float fold = clamp(8.0*(blade.y-0.5),-1.0,1.0);
        float2 tilt = (relief.rg-0.5)*1.12;
        if (broad) {
            tilt += float2(0.19*(blade.x-0.5),0.12*fold);
        } else if (individual) {
            tilt.y += 0.15*fold;
        } else if (fan) {
            tilt += float2(0.14*fold,0.12*blade.x);
        } else {
            // Recover the roll of this pinna from feather()'s per-row brightness.
            const float roll = mask.b-0.81-0.08*cos(4.0*edge);
            tilt += float2(0.19*blade.x*sign(i.uv.x-0.5),0.17*fold+roll*1.6);
        }
        if (!i.front) tilt.x = -tilt.x;
        s.normal = quenchNormalFromMap(i,float3(0.5+tilt*detail,1.0));
        s.roughness = lerp(0.68,(broad ? 0.50 : 0.48)+0.08*edge,detail);
        // A thicker rib absorbs more light. Fade the narrow stripe with the scan,
        // keeping the average transmission on distant crowns.
        const float rib = 1.0-smoothstep(0.015,0.11,edge);
        const float thin = lerp(1.0,0.84+0.23*blade.x+0.17*edge-0.44*rib,detail);
        // Brown pinnae and dry margins have lost the green pigment. Keep their
        // transmitted colour closer to the straw on the upper side.
        const float dry = smoothstep(0.76,1.52,i.color.r/max(i.color.g,0.001));
        const float3 green = broad ? float3(2.55,1.82,0.67) : float3(1.97,1.56,0.72);
        s.backlightTint = lerp(green,float3(1.03,1.08,0.96),dry)*thin;
        if (broad && !individual) s.albedo *= lerp(float3(0.86,0.93,1.06),float3(1.34,1.16,0.91),smoothstep(0.45,0.72,mask.b));
    } else if (quenchMaterial.params[0].w > 0.5 && quenchMaterial.params[0].x > 0.0) {
        // Cordylines and sea oats have no blade atlas.
        s.backlightTint = float3(1.53,1.28,0.83);
    }
    if (quenchMaterial.params[0].w > 0.5) {
        const float visible = islandShade(i.world);
        s.occlusion *= 0.39 + 0.61 * quenchBakedShade(visible, i.world);
        if (i.custom.w < -0.5 && quenchMaterial.params[0].z < 0.5) {
            // Cool skylight in sheltered foliage, strongest at the base.
            const float shelter = (1.0-visible)*saturate(0.79-0.46*s.normal.y);
            s.albedo *= lerp(float3(1,1,1),float3(0.76,0.89,1.13),shelter);
        }
    }
    return s;
}
#endif
#define QUENCH_SURFACE foliage
#define QUENCH_SURFACE_VERTEX plantSway
#include "quench/SurfaceEntries.hlsli"
