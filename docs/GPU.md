# GPU

PowerVR Rogue GE8100. The kernel driver is `drivers/gpu/drm/imagination` with patch 0010, which speaks
to the DDK 1.10 firmware of this tablet (`extract-firmware.sh` takes it from your backup). It is built
into the kernel and starts at boot.

In user space it needs Mesa: the PowerVR Vulkan driver, with Zink on top for OpenGL ES 2.0. Neither
Alpine's Mesa nor the upstream one works here. **It is not a conformant driver**, and Mesa says so when it starts.

## Mesa

Based on commit `67422666a47ffdcb9339e1707cadd772efd8b370` of https://github.com/itsvic-dev/mesa
(Mesa 26.2.3), plus `mesa/pvr-ge8100.patch`. The patch makes the shaders shorter and the driver lighter:

- pairs of operations in one instruction group (`PCO_DEBUG=no_pair` turns it off);
- small uniform buffers loaded into registers before the shader starts;
- fixed blend state compiled into the shader instead of read at run time;
- fewer render passes in Zink, and render targets that are reused.

`PVR_FAST_SHADERS=1` turns on the second and third. It hides `VK_EXT_color_write_enable`.

`scripts/build-mesa.sh` downloads it, applies the patch and builds it for armv7 in an Alpine x86_64 system
under `work/`. The result, `out/mesa-pvr-armv7.tar.gz`, goes into `/opt/mesa-pvr` when `build-rootfs.sh`
runs. On a tablet that already has Alpine:

```
scripts/ssh.sh 'apk add vulkan-loader libdrm libexpat zstd-libs wayland-libs-client libstdc++ libgcc'
scripts/ssh.sh 'tar -xz --no-same-owner -C /' < out/mesa-pvr-armv7.tar.gz
```

## Use

Programs do not use it by default. They do when they start with these variables:

```sh
. /opt/mesa-pvr/env
```

For an OpenRC service, copy that file to `/etc/conf.d/<service>`. The user of the program must be in the
groups `video` and `render`.

Do not set `MESA_LOADER_DRIVER_OVERRIDE`: Mesa must find by itself that display and GPU are two devices.

## Speed

At 1024×600, `PVR_FAST_SHADERS=1`:

| Test | Time per picture |
|---|---|
| clear | 4.7 ms |
| one full screen texture | 11 ms |
| four blended full screen layers | 36 ms |

Each blended layer costs time in proportion to the length of its shader: about 0.5 ms per instruction
group over the full screen. An interface made of many large transparent layers stays around 10 pictures
per second.

## Tests

- 2200 random shaders compared with llvmpipe on a PC: in 8 of them more than 1 % of the pixels differ
  (the limit was 3 % for the first 200). Two were studied: rounding at the edge of a step. The other
  six were not.
- Blending, textures, compute, storage images and page flips give the expected values.
- Not tested: OpenGL ES 3, multisampling, depth-heavy 3D scenes, the Khronos conformance suite.
- Load of the GPU and errors: `/sys/kernel/debug/dri/1/ddk19/state`.
