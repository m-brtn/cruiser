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
