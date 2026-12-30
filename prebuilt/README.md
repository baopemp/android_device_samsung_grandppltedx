# Prebuilt Kernel Image

Place the compiled `3.18.140-baopemp-a17` kernel image at `prebuilt/zImage` before running `mka systemimage` or `mka bootimage`.

You can build `zImage` from source using the GitHub Actions workflow `.github/workflows/build-kernel.yml` or locally with `tools/build_a17_kernel.py`.
