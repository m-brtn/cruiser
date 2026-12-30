#ifndef CRUISER_CAY_WET_HLSLI
#define CRUISER_CAY_WET_HLSLI
// The water on the Cay 172. All her parts share one InstanceDesc::custom, which holds the readings of her panel. The water
// rides in the lower 13 bits of two of them (CayDials::wet in src/sections/CayDials.h).
struct CayWet {
    float soaked; // 0 dry to 1 streaming with rain
    float spray;  // the same of what her floats throw up
    float clock;  // the age of the drops
    bool aloft;   // she flies: the rain comes from ahead, and no roof keeps it off
    bool live;    // WetGlass.h draws the water on her panes
};
float2 cayPacked(float4 custom) { return max(custom.yz,0.0); }
// Knots to the next harbour, and minutes, below 0 without any.
float cayKnots(float4 custom) { return floor((cayPacked(custom).x+0.5)/8192.0); }
float cayMinutes(float4 custom) { return floor((cayPacked(custom).y+0.5)/8192.0)-1.0; }
CayWet cayWet(float4 custom) {
    const float2 low = cayPacked(custom)-8192.0*float2(cayKnots(custom),cayMinutes(custom)+1.0);
    const uint state = uint(max(low.y,0.0)+0.5);
    CayWet w;
    w.clock = max(low.x-1.0,0.0)/256.0;
    w.soaked = float(max(state & 127u,1u)-1u)/125.0;
    w.spray = float((state>>7) & 15u)/15.0;
    w.aloft = (state & 2048u)!=0u;
    w.live = (state & 4096u)!=0u;
    return w;
}
#endif
