@echo off
rem Builds NaviFrame's 136 compute shaders into shaders\out. Needs DXC (set DXC to its full path, or have dxc.exe on PATH).
cd /d "%~dp0"
if not defined DXC set "DXC=dxc.exe"
if not exist out mkdir out
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_192_192r2.cso -DKIND=1 -DCI=192 -DCO=192 -DQ=8 -DS=27 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_192_192r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=192 -DCO=192 -DQ=8 -DS=27 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_192_192r4.cso -DKIND=1 -DCI=192 -DCO=192 -DQ=8 -DS=12 -DN=144 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_192_192r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=192 -DCO=192 -DQ=8 -DS=12 -DN=144 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_128_128r2.cso -DKIND=1 -DCI=128 -DCO=128 -DQ=8 -DS=18 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_128_128r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=128 -DCO=128 -DQ=8 -DS=18 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_128_128r4.cso -DKIND=1 -DCI=128 -DCO=128 -DQ=8 -DS=9 -DN=128 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_128_128r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=128 -DCO=128 -DQ=8 -DS=9 -DN=128 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_96_96r2.cso -DKIND=1 -DCI=96 -DCO=96 -DQ=8 -DS=9 -DN=96 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_96_96r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=96 -DCO=96 -DQ=8 -DS=9 -DN=96 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_96_96r4.cso -DKIND=1 -DCI=96 -DCO=96 -DQ=8 -DS=9 -DN=96 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_96_96r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=96 -DCO=96 -DQ=8 -DS=9 -DN=96 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_64_64r2.cso -DKIND=1 -DCI=64 -DCO=64 -DQ=8 -DS=9 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_64_64r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=64 -DCO=64 -DQ=8 -DS=9 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_64_64r4.cso -DKIND=1 -DCI=64 -DCO=64 -DQ=8 -DS=9 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_64_64r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=64 -DCO=64 -DQ=8 -DS=9 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_48_48r2.cso -DKIND=1 -DCI=48 -DCO=48 -DQ=4 -DS=6 -DN=72 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_48_48r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=48 -DCO=48 -DQ=4 -DS=6 -DN=72 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_48_48r4.cso -DKIND=1 -DCI=48 -DCO=48 -DQ=4 -DS=6 -DN=72 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_48_48r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=48 -DCO=48 -DQ=4 -DS=6 -DN=72 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_24_24r2.cso -DKIND=1 -DCI=24 -DCO=24 -DQ=4 -DS=6 -DN=36 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_24_24r2.cso -DSOFTWARE=1 -DKIND=1 -DCI=24 -DCO=24 -DQ=4 -DS=6 -DN=36 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s1_24_24r4.cso -DKIND=1 -DCI=24 -DCO=24 -DQ=4 -DS=6 -DN=36 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_1_24_24r4.cso -DSOFTWARE=1 -DKIND=1 -DCI=24 -DCO=24 -DQ=4 -DS=6 -DN=36 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_20_96r2.cso -DKIND=0 -DCI=20 -DCO=96 -DQ=8 -DS=4 -DN=20 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_20_96r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=20 -DCO=96 -DQ=8 -DS=4 -DN=20 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_20_96r4.cso -DKIND=0 -DCI=20 -DCO=96 -DQ=8 -DS=4 -DN=20 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_20_96r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=20 -DCO=96 -DQ=8 -DS=4 -DN=20 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_96_192r2.cso -DKIND=0 -DCI=96 -DCO=192 -DQ=8 -DS=8 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_96_192r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=96 -DCO=192 -DQ=8 -DS=8 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_96_192r4.cso -DKIND=0 -DCI=96 -DCO=192 -DQ=8 -DS=8 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_96_192r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=96 -DCO=192 -DQ=8 -DS=8 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_64r2.cso -DKIND=0 -DCI=32 -DCO=64 -DQ=8 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_64r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=64 -DQ=8 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_64r4.cso -DKIND=0 -DCI=32 -DCO=64 -DQ=8 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_64r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=64 -DQ=8 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_64_128r2.cso -DKIND=0 -DCI=64 -DCO=128 -DQ=8 -DS=8 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_64_128r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=64 -DCO=128 -DQ=8 -DS=8 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_64_128r4.cso -DKIND=0 -DCI=64 -DCO=128 -DQ=8 -DS=8 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_64_128r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=64 -DCO=128 -DQ=8 -DS=8 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_48r2.cso -DKIND=0 -DCI=32 -DCO=48 -DQ=4 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_48r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=48 -DQ=4 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_48r4.cso -DKIND=0 -DCI=32 -DCO=48 -DQ=4 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_48r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=48 -DQ=4 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_48_96r2.cso -DKIND=0 -DCI=48 -DCO=96 -DQ=8 -DS=4 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_48_96r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=48 -DCO=96 -DQ=8 -DS=4 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_48_96r4.cso -DKIND=0 -DCI=48 -DCO=96 -DQ=8 -DS=4 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_48_96r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=48 -DCO=96 -DQ=8 -DS=4 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_24r2.cso -DKIND=0 -DCI=32 -DCO=24 -DQ=4 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_24r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=24 -DQ=4 -DS=4 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_32_24r4.cso -DKIND=0 -DCI=32 -DCO=24 -DQ=4 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_32_24r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=32 -DCO=24 -DQ=4 -DS=4 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_24_48r2.cso -DKIND=0 -DCI=24 -DCO=48 -DQ=4 -DS=4 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_24_48r2.cso -DSOFTWARE=1 -DKIND=0 -DCI=24 -DCO=48 -DQ=4 -DS=4 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s0_24_48r4.cso -DKIND=0 -DCI=24 -DCO=48 -DQ=4 -DS=4 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_0_24_48r4.cso -DSOFTWARE=1 -DKIND=0 -DCI=24 -DCO=48 -DQ=4 -DS=4 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_192_96r2.cso -DKIND=2 -DCI=192 -DCO=96 -DQ=8 -DS=3 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_192_96r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=192 -DCO=96 -DQ=8 -DS=3 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_192_96r4.cso -DKIND=2 -DCI=192 -DCO=96 -DQ=8 -DS=3 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_192_96r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=192 -DCO=96 -DQ=8 -DS=3 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_96_16r2.cso -DKIND=2 -DCI=96 -DCO=16 -DQ=4 -DS=2 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_96_16r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=96 -DCO=16 -DQ=4 -DS=2 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_96_16r4.cso -DKIND=2 -DCI=96 -DCO=16 -DQ=4 -DS=2 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_96_16r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=96 -DCO=16 -DQ=4 -DS=2 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_128_64r2.cso -DKIND=2 -DCI=128 -DCO=64 -DQ=8 -DS=2 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_128_64r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=128 -DCO=64 -DQ=8 -DS=2 -DN=64 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_128_64r4.cso -DKIND=2 -DCI=128 -DCO=64 -DQ=8 -DS=2 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_128_64r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=128 -DCO=64 -DQ=8 -DS=2 -DN=64 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_64_16r2.cso -DKIND=2 -DCI=64 -DCO=16 -DQ=4 -DS=2 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_64_16r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=64 -DCO=16 -DQ=4 -DS=2 -DN=32 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_64_16r4.cso -DKIND=2 -DCI=64 -DCO=16 -DQ=4 -DS=2 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_64_16r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=64 -DCO=16 -DQ=4 -DS=2 -DN=32 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_96_48r2.cso -DKIND=2 -DCI=96 -DCO=48 -DQ=4 -DS=2 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_96_48r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=96 -DCO=48 -DQ=4 -DS=2 -DN=48 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_96_48r4.cso -DKIND=2 -DCI=96 -DCO=48 -DQ=4 -DS=2 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_96_48r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=96 -DCO=48 -DQ=4 -DS=2 -DN=48 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_48_16r2.cso -DKIND=2 -DCI=48 -DCO=16 -DQ=4 -DS=2 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_48_16r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=48 -DCO=16 -DQ=4 -DS=2 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_48_16r4.cso -DKIND=2 -DCI=48 -DCO=16 -DQ=4 -DS=2 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_48_16r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=48 -DCO=16 -DQ=4 -DS=2 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_48_24r2.cso -DKIND=2 -DCI=48 -DCO=24 -DQ=4 -DS=2 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_48_24r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=48 -DCO=24 -DQ=4 -DS=2 -DN=24 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_48_24r4.cso -DKIND=2 -DCI=48 -DCO=24 -DQ=4 -DS=2 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_48_24r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=48 -DCO=24 -DQ=4 -DS=2 -DN=24 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_24_16r2.cso -DKIND=2 -DCI=24 -DCO=16 -DQ=4 -DS=2 -DN=12 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_24_16r2.cso -DSOFTWARE=1 -DKIND=2 -DCI=24 -DCO=16 -DQ=4 -DS=2 -DN=12 -DROWS=2 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\s2_24_16r4.cso -DKIND=2 -DCI=24 -DCO=16 -DQ=4 -DS=2 -DN=12 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E share /Fo out\scpu_2_24_16r4.cso -DSOFTWARE=1 -DKIND=2 -DCI=24 -DCO=16 -DQ=4 -DS=2 -DN=12 -DROWS=4 share.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hconv2.cso -DKIND=0 -DPARTS=2 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hcpu_conv2.cso -DSOFTWARE=1 -DKIND=0 -DPARTS=2 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hconv3a.cso -DKIND=1 -DPARTS=1 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hcpu_conv3a.cso -DSOFTWARE=1 -DKIND=1 -DPARTS=1 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hconv3b.cso -DKIND=1 -DPARTS=3 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hcpu_conv3b.cso -DSOFTWARE=1 -DKIND=1 -DPARTS=3 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hupa.cso -DKIND=2 -DPARTS=2 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hcpu_upa.cso -DSOFTWARE=1 -DKIND=2 -DPARTS=2 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hupb.cso -DKIND=2 -DPARTS=8 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E fan /Fo out\hcpu_upb.cso -DSOFTWARE=1 -DKIND=2 -DPARTS=8 -DSTEP=8 fan.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E conv /Fo out\hwide_conv.cso -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E conv /Fo out\hcpu_wide_conv.cso -DSOFTWARE=1 -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E tiled /Fo out\hwide_tiled.cso -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E tiled /Fo out\hcpu_wide_tiled.cso -DSOFTWARE=1 -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E up /Fo out\hwide_up.cso -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E up /Fo out\hcpu_wide_up.cso -DSOFTWARE=1 -DSMALL=0 flowfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E split /Fo out\hsplit2.cso -DROWS=2 -DSMALL=0 splitfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E split /Fo out\hcpu_split2.cso -DSOFTWARE=1 -DROWS=2 -DSMALL=0 splitfast.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E stem /Fo out\nstem.cso -DSTEM front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E stem /Fo out\ncpu_stem.cso -DSOFTWARE=1 -DSTEM front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E body /Fo out\nbody4.cso -DBODY -DINPUT=2097152 -DOUTPUT=5242880 -DWEIGHTS=8192 front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E body /Fo out\ncpu_body4.cso -DSOFTWARE=1 -DBODY -DINPUT=2097152 -DOUTPUT=5242880 -DWEIGHTS=8192 front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E body /Fo out\nbody6.cso -DBODY -DINPUT=5242880 -DOUTPUT=8388608 -DWEIGHTS=32768 front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E body /Fo out\ncpu_body6.cso -DSOFTWARE=1 -DBODY -DINPUT=5242880 -DOUTPUT=8388608 -DWEIGHTS=32768 front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E tip /Fo out\ntip.cso -DTIP front.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E tip /Fo out\ncpu_tip.cso -DSOFTWARE=1 -DTIP front.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\ap4.cso -DPACKED=0 -DINPUT=2097152 -DOUTPUT=5242880 -DWEIGHTS=8192 tile.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\ap6.cso -DPACKED=0 -DINPUT=5242880 -DOUTPUT=8388608 -DWEIGHTS=32768 tile.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E main -DSOFTWARE=1 /Fo out\acpu_p4.cso -DPACKED=0 -DINPUT=2097152 -DOUTPUT=5242880 -DWEIGHTS=8192 tile.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E main -DSOFTWARE=1 /Fo out\acpu_p6.cso -DPACKED=0 -DINPUT=5242880 -DOUTPUT=8388608 -DWEIGHTS=32768 tile.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E refine /Fo out\brefine.cso flow.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E pool /Fo out\bpool.cso flow.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E refine /Fo out\bcpu_refine.cso -DSOFTWARE=1 flow.hlsl || exit /b 1
"%DXC%" -enable-16bit-types /O3 /T cs_6_6 /E pool /Fo out\bcpu_pool.cso -DSOFTWARE=1 flow.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types -O3 -T cs_6_6 -E compose -Fo out\vcompose.cso ..\hud.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types -O3 -T cs_6_6 -E compose -Fo out\vcpu_compose.cso -DSOFTWARE=1 ..\hud.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types -O3 -T cs_6_6 -E compose -Fo out\vplain.cso -DPLAIN=1 ..\hud.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types -O3 -T cs_6_6 -E compose -Fo out\vcpu_plain.cso -DSOFTWARE=1 -DPLAIN=1 ..\hud.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\ap2.cso -DPACKED=0 p2.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\ap8.cso -DPACKED=0 p8.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E reduce /Fo out\greduce.cso resolve.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E joinFeatures /Fo out\gjoinFeatures.cso resolve.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E resize18 /Fo out\gresize18.cso resolve.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\acpu_p2.cso -DSOFTWARE=1 -DPACKED=0 p2.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E main /Fo out\acpu_p8.cso -DSOFTWARE=1 -DPACKED=0 p8.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E reduce /Fo out\gcpu_reduce.cso -DSOFTWARE=1 resolve.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E joinFeatures /Fo out\gcpu_joinFeatures.cso -DSOFTWARE=1 resolve.hlsl || exit /b 1
"%DXC%" -nologo -enable-16bit-types /O3 /T cs_6_6 /E resize18 /Fo out\gcpu_resize18.cso -DSOFTWARE=1 resolve.hlsl || exit /b 1
