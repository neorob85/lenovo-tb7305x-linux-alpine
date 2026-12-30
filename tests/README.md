# Tests for the GPU and the H.264 decoder

They are useful after a change to the drivers or to Mesa. The tablet does not need them to work.

```
scripts/build-mesa.sh        # if you have not done it yet
tests/build.sh               # creates out/tests
tar -C out -cz tests | scripts/ssh.sh 'tar -xz -C /root'
```

Then, on the tablet, in `/root/tests`. Stop the programs that use the screen first.

## GPU

```
. /opt/mesa-pvr/env
./pixels         # right pixels, and the time of common operations: the last line must be PASS
./speed          # time of 1 and 8 full screen layers with different shaders
./kms            # draws on the screen for two seconds: about 58.8 pictures per second
```

**Random shaders**, compared with the software renderer of a PC. On the PC (packages
`libegl-dev libgles-dev libgbm-dev`):

```
python3 tests/gpu/gen.py 200 1 > shaders.txt          # 200 shaders, seed 1
gcc -O2 -o shaders-pc tests/gpu/shaders.c -lEGL -lGLESv2 -lgbm
SURFACELESS=1 LIBGL_ALWAYS_SOFTWARE=1 ./shaders-pc shaders.txt pc.raw
```

Copy `shaders.txt` to the tablet, run `./shaders shaders.txt gpu.raw` there, copy `gpu.raw` back, then:

```
python3 tests/gpu/cmp.py pc.raw gpu.raw
```

A few shaders with different pixels can be only rounding at the edge of a step. `gpu/split.py` helps to
find the instruction.

## H.264 decoder

`vdtest` finds the decoder by itself. The options are at the top of `h264/vdtest.c`.

```
./vdtest -q video.h264           # speed
./vdtest -q -l -t video.h264     # delay of each picture
./vdtest -q -z -r 1 video.h264   # damaged data: it must end, whatever the pictures are
```

To check that the pictures are right you need, for every stream, the reference made by the CPU. On the PC:

```
ffmpeg -i video.h264 -pix_fmt nv12 -fps_mode passthrough -f framemd5 video.md5
```

Then, on the tablet (it needs `apk add python3`), with all the `.h264` and `.md5` files in one directory:

```
./suite.sh /root/streams
```

The JVT conformance streams are published by the ITU and are not included here. Those for FMO, ASO and SP
slices do not work: the decoder does not support them.
