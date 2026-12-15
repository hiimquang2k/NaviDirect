#pragma once
#include <d3d12.h>
struct NFContext;
// Inputs are 1920x1080 RGBA8 color, 1280x720 RG16F motion (fraction of the screen) and R32F inverted depth.
// Color and depth alternate between two textures: write each frame to NFColor and NFDepth before NFRecord.
HRESULT NFCreate(ID3D12Device*,ID3D12Resource* color,ID3D12Resource* motion,ID3D12Resource* depth,ID3D12Resource* output,NFContext**);
HRESULT NFRecord(NFContext*,ID3D12GraphicsCommandList*,BOOL reset);
ID3D12Resource* NFColor(NFContext*,bool reset);
ID3D12Resource* NFDepth(NFContext*,bool reset);
void NFHud(NFContext*,bool detect); // detect=false: the input has no HUD
const char* NFError();
int NFMode(NFContext*); // 0: 2.9a, 1: 2.10a, 2: 2.10b
void NFRelease(NFContext*);
unsigned NFMotion(NFContext*); // how many of 510 screen tiles moved more than 8 pixels, a few frames ago
extern bool NFTestAmd; // tests only: as if Scroll Lock chose AMD
extern unsigned NFBlock; // frames per log block
extern bool NFTestSync; // tests only: wait for loading, so every frame is NaviFrame
