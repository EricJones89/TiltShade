#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>

namespace Shade {
struct Point {
    float x,y;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(float k) const { return {x*k,y*k}; }
    float length() const { return std::hypot(x,y); }
};
struct Box {
    float x,y,w,h;
    bool contains(Point p) const { return p.x>=x && p.x<=x+w && p.y>=y && p.y<=y+h; }
};
enum class FeatureKind {
    Ice, Rubber, Gravel, Conveyor, LightSwitch, PressurePlate, Gate,
    TimedGate, Shadow, Mirror, Magnet, OneWay, Rescue
};
struct Feature {
    FeatureKind kind=FeatureKind::Ice;
    Box bounds{};
    Point axis{1,0};
    int link=-1;
    float state=0;
    float offset=0;
    Point center() const { return {bounds.x+bounds.w*.5f,bounds.y+bounds.h*.5f}; }
};
constexpr int MaxLevelFeatures=16;
inline bool isFloorFeature(FeatureKind k) {
    return k==FeatureKind::Ice || k==FeatureKind::Rubber || k==FeatureKind::Gravel || k==FeatureKind::Conveyor;
}
inline bool isGateFeature(FeatureKind k) {
    return k==FeatureKind::Gate || k==FeatureKind::TimedGate || k==FeatureKind::OneWay;
}
inline Box inflate(Box b,float amount) {
    return {b.x-amount,b.y-amount,b.w+2*amount,b.h+2*amount};
}
// Protected route masks from the campaign's verified no-upgrade
// reference paths. Dynamic gates are placed off these cells.
constexpr std::uint64_t CampaignRouteMask[60][2]={
    {0xf709509508518df0ULL,0x0000000000000000ULL},
    {0x07ffc01ffc004ffcULL,0x0000000000000000ULL},
    {0x00780490497c9c0fULL,0x0000000000000000ULL},
    {0x0090091791c3183fULL,0x000000000000000fULL},
    {0x00ff1811ff07ffc0ULL,0x0000000000000000ULL},
    {0xf7a14b1490cf0800ULL,0x0000000000000003ULL},
    {0x00f00910d1051fdfULL,0x0000000000000000ULL},
    {0x03ff3011f8008ff8ULL,0x0000000000000000ULL},
    {0xff119119109109f0ULL,0x0000000000000001ULL},
    {0x001ffd1858878800ULL,0x0000000000000000ULL},
    {0xf7894894b84e0c00ULL,0x0000000000000000ULL},
    {0x01be3e33ff019fffULL,0x0000000000000000ULL},
    {0x00780490691e9f0fULL,0x0000000000000000ULL},
    {0x0fc784d848848878ULL,0x0000000000000000ULL},
    {0x03e063f7fe37efc6ULL,0x0000000000000000ULL},
    {0xf83983d82482483cULL,0x00000000000000feULL},
    {0x8108189789409c0fULL,0x000000000000001fULL},
    {0x07f860f3c0078ff8ULL,0x0000000000000000ULL},
    {0x024f2492482c8ef8ULL,0x000000000000003cULL},
    {0xf0093c9248648c78ULL,0x0000000000000000ULL},
    {0x80380690c9089f8fULL,0x0000000000000001ULL},
    {0xf401c018c0ffeffeULL,0x000000000000007fULL},
    {0x01e01211e10f1f9fULL,0x0000000000000000ULL},
    {0xc0c408538de0f800ULL,0x0000000000000007ULL},
    {0x00c01ff1ff07dfc7ULL,0x0000000000000000ULL},
    {0x003ef239b08f0830ULL,0x0000000000000000ULL},
    {0x00e00b10d135ffc0ULL,0x0000000000000000ULL},
    {0x07fe6033fc7fcc0cULL,0x0000000000000000ULL},
    {0x00600f1e99b8980fULL,0x0000000000000000ULL},
    {0xf011f19dc8c78800ULL,0x0000000000000001ULL},
    {0x00d00917915b1dbfULL,0x0000000000000007ULL},
    {0xf7f94017f8008ff8ULL,0x0000000000000030ULL},
    {0x00f00910f1e71bdfULL,0x0000000000000000ULL},
    {0xc0440450457cdc0fULL,0x0000000000000007ULL},
    {0x07ffc01ffc004ffcULL,0x0000000000000000ULL},
    {0xf999889c88488cf8ULL,0x00000000000000f1ULL},
    {0x804804904b64bfcfULL,0x0000000000000007ULL},
    {0x03fc3071301f8ff8ULL,0x0000000000000018ULL},
    {0xf709509508508df8ULL,0x0000000000000000ULL},
    {0xf8898c9848878818ULL,0x00000000000000f8ULL},
    {0x00d00b1fa183181fULL,0x0000000000000007ULL},
    {0xf1813013c007ffffULL,0x000000000000000fULL},
    {0x0078e49bc98c980fULL,0x0000000000000000ULL},
    {0xc01e39b688498cf0ULL,0x0000000000000000ULL},
    {0x03f061f7f0018ff8ULL,0x0000000000000000ULL},
    {0xf0217315b04b0cf0ULL,0x0000000000000003ULL},
    {0x00f0091091d9df07ULL,0x000000000000000cULL},
    {0xcc07c017f8008ff8ULL,0x000000000000007fULL},
    {0x00f00916d1651fdfULL,0x0000000000000006ULL},
    {0xc857859848878800ULL,0x00000000000000fdULL},
    {0xf199199388288ef8ULL,0x0000000000000000ULL},
    {0x07fec03bfce04ffcULL,0x0000000000000003ULL},
    {0x03f021b30af0b80fULL,0x0000000000000030ULL},
    {0xf0237fbc48878818ULL,0x0000000000000003ULL},
    {0x810830f3ff3f1e1fULL,0x000000000000001fULL},
    {0x024f2c92c8248e78ULL,0x000000000000003cULL},
    {0x0370191091e93b9eULL,0x000000000000003cULL},
    {0x075e6733ff03ffe3ULL,0x000000000000001cULL},
    {0x31fb18b78b40fc00ULL,0x000000000000000cULL},
    {0xf4c9c4d84484c878ULL,0x0000000000000078ULL},
};
constexpr std::uint64_t RewardRouteMask[60][2]={
#include "RewardRouteMask.inl"
};
// A hard/remix tower occupies one slot unused by the known reference
// solution; original loadouts remain possible.
constexpr int CampaignRemixSlot[60]={0,0,0,0,0,0,0,0,0,0,0,0,2,0,0,0,0,0,0,0,0,3,1,1,3,1,0,0,0,0,1,0,0,3,0,0,0,1,0,3,0,2,2,4,0,1,0,1,0,1,5,2,2,5,2,2,2,2,2,2};
// Independent ray/box clipping for dynamic occluders, mirrors and walls.
inline float clipRay(Point origin,Point dir,float maxDistance,Box b) {
    if(b.w<=0 || b.h<=0) return maxDistance;
    float lo=0, hi=maxDistance;
    const auto clip=[&](float a,float v,float size){
        if(std::abs(v)<1e-6f) return a<=0 && a+size>=0;
        const float u=a/v, w=(a+size)/v;
        lo=std::max(lo,std::min(u,w)); hi=std::min(hi,std::max(u,w));
        return lo<=hi;
    };
    return clip(b.x-origin.x,dir.x,b.w) && clip(b.y-origin.y,dir.y,b.h)?lo:maxDistance;
}
}
