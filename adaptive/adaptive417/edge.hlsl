// The tensor layout follows the output size, independent of render scale.
// Only the 2560 x 1440 shader bank uses these kernels.
RWByteAddressBuffer scratch : register(u13);
uint2 border(uint id, uint width, uint height) {
    uint span = width + 6;
    if (id < span) return uint2(id, 0);
    id -= span;
    if (id < height) return uint2(0, id + 1);
    id -= height;
    if (id < 5 * height) return uint2(width + 1 + id % 5, 1 + id / 5);
    return uint2(id - 5 * height, height + 1);
}
[numthreads(32,1,1)]
void clearEdge(uint id : SV_DispatchThreadID) {
#if PASS == 7
    if (id >= 3452) return;
    uint2 p = border(id,640,360);
    uint addr = p.y * 15392 + p.x * 16;
    scratch.Store4(addr,0);
    scratch.Store4(addr + 8342464,0);
#else
    if (id >= 6892) return;
    uint2 p = border(id,1280,720);
    uint addr = p.y * 30752 + p.x * 16;
#if PASS == 2
    scratch.Store4(addr,0);
#elif PASS == 4
    scratch.Store4(addr + 22329152,0);
    // Tensor 3 uses half-output coordinates with its own physical row pitch.
    uint second = 44658304 + p.y * 15392 + p.x * 16;
    scratch.Store4(second,0);
    scratch.Store4(second + 8342464,0);
#elif PASS == 9
    scratch.Store4(addr + 44658304,0);
#endif
#endif
}
// SPDX-License-Identifier: GPL-2.0-or-later
