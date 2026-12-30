// The pixel's short side on a surface (m), for fades of what comes out of a texture: seen at a shallow angle the pixel
// is many times longer than wide, and the anisotropic filter averages along its length by itself. Fading by the long
// side took the grain and the cracks out of a floor from 5 m on. Beyond the 16 taps of the filter the length counts.
// Noise worked out in the shader has no such filter: it goes by the long side, or along its own axis (pixelAlong).
float pixelAcross(float2 p) {
    const float2 dx = ddx(p), dy = ddy(p);
    const float span = max(length(dx),length(dy));
    return max(abs(dx.x*dy.y-dx.y*dy.x)/max(1e-6,span),span/16.0);
}
// The pixel's extent along one coordinate: planks seen lengthwise keep their seams and fibres.
float pixelAlong(float p) { return length(float2(ddx(p),ddy(p))); }

// World-space slope of a sampled height in metres. Clamp the slope
// at silhouettes without requiring a second texture or a tangent basis.
QuenchSurface relief(QuenchSurface s, float3 p, float height) {
    const float3 dx = ddx(p), dy = ddy(p);
    const float3 u = cross(dy, s.normal), v = cross(s.normal, dx);
    const float det = dot(dx,u);
    const float3 grad = (ddx(height)*u + ddy(height)*v) * (sign(det)/max(1e-8,abs(det)));
    s.normal = normalize(s.normal - grad * rsqrt(1.0 + dot(grad,grad)));
    return s;
}
