// The glare of a lamp on shore, in the vertex stage: for the yard, the summits and the port.
// These cards represent the image of the sources in the eye. They have
// no light volume, cast no shadows and pass through the usual depth and
// atmospheric tests. The four corners of each lens share its true centre.
void shoreLight(inout QuenchVertexIn v, InstanceData instance) {
    float3 centre = v.position - float3(.125*v.uv,0);
    float3 world = mul(instance.model,float4(centre,1)).xyz;
    float3 eye = quenchFrame.cameraPos.xyz;
    float dist = max(1., length(eye-world));
    float3 ray = mul((eye-world)/dist, (float3x3)instance.model);
    float3 right = normalize(float3(ray.z,0,-ray.x) + float3(1.e-5,0,0));
    float3 up = cross(ray,right);
    float2 heights = max(0., float2(eye.y,world.y)-instance.custom.y);
    // Tangents to sea level on a sphere of radius 6371 km. No refraction.
    float horizon = 3570.*(sqrt(heights.x)+sqrt(heights.y));
    float haze = .15*smoothstep(24.,78.,dist) + .85*smoothstep(125.,530.,dist);
    float show = haze*(1.-smoothstep(.88*horizon,max(horizon,1.),dist));
    // Estimated output with the inverse-square falloff compressed for a
    // dark-adapted eye. Quench applies extinction by mist and sea haze.
    float gain = 1./sqrt(1.+dist*dist/3220000.);
    float pixel = 2.*quenchFrame.screen.w / max(.1,length(quenchFrame.viewProjStable[1].xyz));
    float radius = .084 + dist * max(.00215, 3.40*pixel);
    v.position = centre + .19*ray + radius*(right*v.uv.x + up*v.uv.y);
    v.normal = ray;
    v.color.a = show*gain;
}
