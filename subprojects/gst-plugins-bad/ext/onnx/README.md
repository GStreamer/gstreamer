ONNX Build Instructions


### Build

 1. do a recursive checkout of [onnxruntime tag 1.16.3](https://github.com/microsoft/onnxruntime)
 2. `$SRC_DIR` and `$BUILD_DIR` are local source and build directories
 3. To run with CUDA, both [CUDA](https://developer.nvidia.com/cuda-downloads) and [cuDNN](https://docs.nvidia.com/deeplearning/cudnn/archives/cudnn_762/cudnn-install/index.html) libraries must be installed.

```
$ cd $SRC_DIR
$ git clone --recursive https://github.com/microsoft/onnxruntime.git && cd onnxruntime && git checkout -b v1.16.3 refs/tags/v1.16.3
$ mkdir $BUILD_DIR/onnxruntime && cd $BUILD_DIR/onnxruntime
$ apt-get update && apt-get install -y libeigen3-dev
```

1. CPU
```
$ cmake -Donnxruntime_BUILD_SHARED_LIB=ON -DBUILD_TESTING=OFF -Donnxruntime_BUILD_UNIT_TESTS=OFF -Donnxruntime_USE_PREINSTALLED_EIGEN=ON -Deigen_SOURCE_PATH=/usr/include/eigen3 $SRC_DIR/onnxruntime/cmake && make -j$(nproc) && sudo make install
```
2. CUDA
```
cmake -Donnxruntime_BUILD_SHARED_LIB=ON -DBUILD_TESTING=OFF -Donnxruntime_BUILD_UNIT_TESTS=OFF -Donnxruntime_USE_CUDA=ON -Donnxruntime_CUDA_HOME=/usr/local/cuda -Donnxruntime_CUDNN_HOME=/usr/local/cuda -DCMAKE_CUDA_ARCHITECTURES=native -DCMAKE_CUDA_COMPILER=/usr/local/cuda/bin/nvcc -Donnxruntime_USE_PREINSTALLED_EIGEN=ON -Deigen_SOURCE_PATH=/usr/include/eigen3 $SRC_DIR/onnxruntime/cmake && make -j$(nproc) && sudo make install
```
3. Intel oneDNN

3.0 install [intel oneDNN](https://www.intel.com/content/www/us/en/developer/tools/oneapi/onednn.html)

3.1 clone, build and install [Khronos OpenCL SDK](https://github.com/KhronosGroup/OpenCL-SDK.git). Build dependencies for Fedora are

`sudo dnf install libudev-devel libXrandr-devel  mesa-libGLU-devel mesa-libGL-devel    libX11-devel intel-opencl`

3.2 build and install `onnxruntime` :
```
cmake -Donnxruntime_BUILD_SHARED_LIB=ON -DBUILD_TESTING=OFF -Donnxruntime_BUILD_UNIT_TESTS=OFF -Donnxruntime_USE_DNNL=ON -Donnxruntime_DNNL_GPU_RUNTIME=ocl -Donnxruntime_DNNL_OPENCL_ROOT=$SRC_DIR/OpenCL-SDK/install  $SRC_DIR/onnxruntime/cmake && make -j$(nproc) && sudo make install
```

4. ROCm (AMD GPU)

On Fedora 45+, the ROCm execution provider is available as a pre-built package:

```
sudo dnf install onnxruntime-rocm-devel
```

The ROCm onnxruntime libraries are installed to `/usr/lib64/rocm/lib/`,

```
PKG_CONFIG_PATH=/usr/lib64/rocm/lib/pkgconfig:$PKG_CONFIG_PATH \
LD_LIBRARY_PATH=/usr/lib64/rocm/lib:$LD_LIBRARY_PATH \
meson setup <builddir>
```

Missing abseil linkage (onnxruntime-rocm <= 1.22.2):
`libonnxruntime_providers_rocm.so` uses abseil symbols but does not declare the dependency on
`libabsl_raw_hash_set`. This causes a runtime error when loading the ROCm provider:

Temporary hack:
Meson sets `LD_PRELOAD` to work around this when the ROCm
onnxruntime is detected. No manual action is required when building with meson devenv.

Selecting the GPU at runtime:

If the system has multiple GPUs (e.g. a discrete AMD GPU and an integrated Vega), set
`HIP_VISIBLE_DEVICES` to select the correct device before running the pipeline:

```
export HIP_VISIBLE_DEVICES=0   # 0 = first GPU reported by rocm-smi
```

Without this, ROCm may pick the wrong device. Verify GPU usage during inference with:

```
rocm-smi --showpids
```

5. MIGraphX (AMD GPU)

MIGraphX EP is not available as a pre-built package and must be compiled from source.

5.1 Install MIGraphX and ROCm dependencies:

```
sudo dnf install migraphx-devel miopen-devel rocblas-devel patch
```

5.2 Clone and build onnxruntime with the MIGraphX EP:

```
git clone --recursive --branch v1.22.2 https://github.com/microsoft/onnxruntime.git
cd onnxruntime
./build.sh \
    --config Release \
    --parallel \
    --build_shared_lib \
    --use_migraphx \
    --migraphx_home /usr \
    --skip_submodule_sync \
    --compile_no_warning_as_error \
    --allow_running_as_root \
    --cmake_extra_defines \
        CMAKE_INSTALL_PREFIX=/usr/local \
        CMAKE_INSTALL_LIBDIR=lib64
cmake --install build/Linux/Release --prefix /usr/local
sudo ldconfig
```

Note: `--compile_no_warning_as_error` is required on GCC 16+ due to stricter check
`--migraphx_home /usr` matches the Fedora RPM install layout for MIGraphX.

5.3 Configure GStreamer pointing to the onnxruntime install:

```
PKG_CONFIG_PATH=/usr/local/lib64/pkgconfig:$PKG_CONFIG_PATH \
LD_LIBRARY_PATH=/usr/local/lib64:$LD_LIBRARY_PATH \
meson setup <builddir> -Dgst-plugins-bad:onnx=enabled -Dgst-plugins-bad:onnx-require-eps=migraphx
```

When onnxruntime is detected in `/usr/local`, meson automatically sets `PKG_CONFIG_PATH`,
`LD_LIBRARY_PATH`, and `HIP_VISIBLE_DEVICES=0` in the devenv. No manual action is required
when building with meson devenv.

5.4 Note that if `ORT_MIGRAPHX_MODEL_CACHE_PATH` is set, it overrides the
model-cache-dir option since the env var is read directly by the MIGraphX
implementation.

6. Vitis AI (AMD NPU)

Similar to MIGraphX, the Vitis AI EP is not available as a pre-built package
and must be compiled from source. Follow steps 5.2 and 5.3 above with these
changes:

* Download and extract the RyzenAI SDK which provides the Vitis AI
  runtime dependencies.
* Clone onnxruntime
* Pass `--use_vitisai` to `./build.sh`
  - Remove the migraphx options if you don't want to build that
* Pass `-Dgst-plugins-bad:onnx-require-eps=vitisai` to the GStreamer `meson setup`
  command.

6.1 Set the `vitisai-config-file` property to pass a Vitis AI configuration
file to the execution provider, for example:

```
onnxinference execution-provider=vitisai \
    vitisai-config-file=/path/to/vaip_config.json
```

7. HIP (AMD GPU, dynamically loaded EP)

The HIP EP is not built into onnxruntime. It is shipped as a separate
execution provider library and loaded dynamically at runtime, which
requires onnxruntime >= 1.22.

7.1 Install the HIP EP, then point `MORPHIZEN_EP_LIB` at the EP library
before running the pipeline:

```
export MORPHIZEN_EP_LIB=/opt/hip-ep/lib/libhipgpu.so
```

7.2 On a multi-GPU system, select the GPU with the `device` property
(card index, e.g. `device=1`). Without it, all detected HIP GPUs are
passed to the EP.

8. Windows ML

On Windows, the plugin can be built against the Microsoft-provided ONNX Runtime
using the onnx-winml option:
```
meson setup <builddir> -Dgst-plugins-bad:onnx-winml=enabled
```

9. Core ML (Apple GPU and Neural Engine)

Any onnxruntime release >= 1.21 can be used.

9.1 Build and install onnxruntime with the Core ML EP:

```
git clone --recursive --branch v1.31.0 https://github.com/microsoft/onnxruntime.git
cd onnxruntime
./build.sh \
    --config Release \
    --parallel \
    --build_shared_lib \
    --use_coreml \
    --skip_tests \
    --cmake_extra_defines CMAKE_INSTALL_PREFIX=$HOME/onnxruntime
cmake --install build/MacOS/Release
```

Alternatively, you can use the prebuilt `onnxruntime-osx-arm64`
[release](https://github.com/microsoft/onnxruntime/releases), which
includes the Core ML EP. However, its pkg-config file [contains wrong paths](https://github.com/microsoft/onnxruntime/pull/32328), so until that's fixed you might need to patch them after extracting:

```
sed -i.bak 's|^includedir=.*|includedir=${prefix}/include|' lib/pkgconfig/libonnxruntime.pc
sed -i.bak 's|^prefix=.*|prefix=${pcfiledir}/../..|' lib/pkgconfig/libonnxruntime.pc
rm lib/pkgconfig/libonnxruntime.pc.bak
```

9.2 Configure GStreamer pointing to the onnxruntime install:

```
PKG_CONFIG_PATH=$HOME/onnxruntime/lib/pkgconfig:$PKG_CONFIG_PATH \
meson setup <builddir> -Dgst-plugins-bad:onnx=enabled -Dgst-plugins-bad:onnx-require-eps=coreml
```

9.3 Select the Core ML compute units with the `device` property: `CPUOnly`,
`CPUAndGPU`, `CPUAndNeuralEngine` or `ALL` (default).

```
onnxinference execution-provider=coreml device=CPUAndGPU
```

Operators that the Core ML backend doesn't support will run on the CPU instead. To check how
much of the model runs on Core ML, set `GST_DEBUG=onnxruntime:4`
and look for "number of nodes supported by CoreML".

Models are currently converted to the `MLProgram` format by default, see [here](https://apple.github.io/coremltools/docs-guides/source/target-conversion-formats.html#default-format) for more details.

9.4 Core ML caches compiled models in `model-cache-dir` by model path, so remember to clear the cache after replacing a model file.

10. NNAPI (Android)

The NNAPI EP is built into the `libonnxruntime.so` shipped in the onnxruntime
Android AAR, so an Android build of onnxruntime with NNAPI enabled is sufficient.
The plugin loads `libonnxruntime.so` by name on Android, or you can point
`GST_ONNXRT_LIBRARY` at it explicitly. When building for Android, pass
`-Dgst-plugins-bad:onnx=enabled -Dgst-plugins-bad:onnx-require-eps=nnapi` to
verify that ONNX Runtime provides NNAPI.

The ONNX Runtime NNAPI EP does not support `model-cache-dir`.

```
onnxinference execution-provider=nnapi model-file=/path/to/model.onnx
```

10.1 The `nnapi-flags` property takes a bitwise OR of the NNAPI EP flags:

* `0x1` - use fp16 relaxation
* `0x2` - use NCHW layout (Android API level 29+)
* `0x4` - prevent NNAPI from using CPU devices. Unsupported ops fall back to
          ONNX Runtime CPU kernels (Android API level 29+)
* `0x8` - use the NNAPI CPU device only (Android API level 29+)

The `0x4` and `0x8` flags are mutually exclusive.

For example, to enable fp16 relaxation:

```
onnxinference execution-provider=nnapi nnapi-flags=1 model-file=/path/to/model.onnx
```
