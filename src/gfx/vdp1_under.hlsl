// The scaled VDP1 framebuffer's underlay (Hornet D0005, closing B0004 for the scaled picture): the native pixels the
// buffer kept from the lists before the shown one (Daytona never erases the VDP1 after boot), each native dot
// repeated over the scaled dots it covers, written into the scaled framebuffer before the list is drawn at scale over
// it. Native dot d covers scaled dots ceil(d * W / w) .. ceil((d + 1) * W / w) - 1 (vdp1_list.h scaled_edge), so the
// dot under scaled dot s is s * w / W (whole division). A widescreen picture (w the wide width) takes the kept dot
// margin to the left of it; its side strips, which the Saturn's buffer never held, take the erase word.
#include "rhi/shaders/rhi_heap.hlsli"

cbuffer Under : register(b0) {
    uint src_index;    // the native framebuffer (R16Uint, 512 x 256)
    uint w, h;         // the display's size (wide: with both margins)
    uint W, H;         // the scaled size
    uint margin;       // the widescreen margin (native dots), 0 at 4:3
    uint erase;        // the erase word (the side strips)
};

struct V {
    float4 pos : SV_Position;
};

V vs_main(uint id : SV_VertexID) {
    V o;
    float2 uv = float2((id << 1) & 2u, id & 2u);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}

uint ps_main(V i) : SV_Target {
    Texture2D<uint> src = gHeapUint[src_index];
    const uint2 s = uint2(i.pos.xy);
    const uint d = s.x * w / W;
    if (d < margin || d >= w - margin) return erase;
    return src.Load(int3(int(d - margin), int(s.y * h / H), 0));
}
