# Compiling ImGui Shaders with nvn-shader-compiler

This document explains how to compile the ImGui shaders using the [nvn-shader-compiler](https://github.com/masagrator/nvn-shader-compiler) and embed them directly in the NSO binary.

> In the original project, the compilation process used exLaunch hooks; it has been replaced by this method, which (in my opinion) is more advantageous—since the game required `glslc` to be included anyway—and also reduces shader compilation complexity.

## Prerequisites

1. **Python 3.x** with packages:
   - `unicorn` (CPU emulator)
   - `pyelftools` (ELF parsing)

2. **nvn-shader-compiler** repository:
   ```bash
   git clone https://github.com/masagrator/nvn-shader-compiler.git
   cd nvn-shader-compiler
   pip install -r requirements.txt
   ```

3. **glslc.elf** - The NVN shader compiler extracted from a Nintendo Switch game.
   - Place `glslc.elf` in the nvn-shader-compiler root directory
   - See the [nvn-shader-compiler README](https://github.com/masagrator/nvn-shader-compiler#tested-glslc-versions) for tested versions and extraction instructions

## Shader Sources

The ImGui shaders are located in:
- Vertex shader: `shaders/Sources/imgui_vsh.glsl`
- Fragment shader: `shaders/Sources/imgui_fsh.glsl`

## Compilation Script

The project includes a Python script at `shaders/compile_shaders.py` that:
1. Compiles GLSL shaders using nvn-shader-compiler
2. Converts the GLSLCoutput to the custom `imgui.bin` format

### Usage

```bash
python3 shaders/compile_shaders.py \
    --nvn-compiler-dir /path/to/nvn-shader-compiler \
    --vsh-source shaders/Sources/imgui_vsh.glsl \
    --fsh-source shaders/Sources/imgui_fsh.glsl \
    [--output-bin romfs/ShaderData/imgui-new.bin] \
    [--opt-level default|none] \
    [--language glsl|gles]
```

### Options

| Option | Required | Description |
|--------|----------|-------------|
| `--nvn-compiler-dir` | Yes | Path to nvn-shader-compiler directory containing glslc.elf and compile_shader.py |
| `--vsh-source` | Yes | Path to vertex shader source (.glsl) |
| `--fsh-source` | Yes | Path to fragment shader source (.glsl) |
| `--output-bin` | No* | Output path for imgui.bin binary format |
| `--opt-level` | No | Optimization level: `default` (default) or `none` |
| `--language` | No | Shader language: `glsl` (default) or `gles` |

*At least one of `--output-bin` or `--output-header` is required.

### Example

```bash
# Using the local nvn-shader-compiler
python3 shaders/compile_shaders.py \
    --nvn-compiler-dir "/The/Patch/To/nvn-shader-compiler" \
    --vsh-source "shaders/Sources/imgui_vsh.glsl" \
    --fsh-source "shaders/Sources/imgui_fsh.glsl" \
    --output-header "src/imgui_backend/imgui_shader_bin.h" \
    --output-bin "romfs/ShaderData/imgui.bin"
```

## How It Works

### Binary Format (imgui.bin)

The compiled shader binary uses a custom format compatible with the NVN backend:

```
Header (16 bytes, 4 × u32 little-endian):
  [0] = Fragment control section offset
  [1] = Vertex control section offset
  [2] = Fragment data (GPU code) offset
  [3] = Vertex data (GPU code) offset

Control sections (each aligned to 0x100):
  - Fragment control data
  - Vertex control data

Data sections (each aligned to 0x100):
  - Fragment GPU machine code
  - Vertex GPU machine code

Total size aligned to 0x1000
```

### Embedding in the NSO

The generated `imgui_shader_bin.h` contains:
```cpp
static const unsigned char imgui_shader_bin[] = { ... };
static const size_t imgui_shader_bin_size = sizeof(imgui_shader_bin);
```

The `createShaders()` function in `imgui_impl_nvn.cpp` uses this embedded binary directly:

```cpp
bd->imguiShaderBinary.size = imgui_shader_bin_size;
bd->imguiShaderBinary.ptr = (u8 *) imgui_shader_bin;
```

This eliminates the need for the shader binary to be present on the SD card at runtime.

## Troubleshooting

### "ModuleNotFoundError: No module named 'unicorn'"
Install dependencies in the nvn-shader-compiler virtual environment:
```bash
cd nvn-shader-compiler
.venv/bin/pip install -r requirements.txt
```

### "glslc.elf not found"
Ensure `glslc.elf` is in the nvn-shader-compiler root directory. You can extract it from a Switch game's exefs using `nx2elf`.

### Compilation fails with "No shader objects attached"
- Ensure both vertex and fragment shaders are provided
- Check that shader sources are valid GLSL 450

### Binary size differs from original
Different glslc versions produce different output sizes. This is normal as long as the format is correct.

## References

- [nvn-shader-compiler GitHub](https://github.com/masagrator/nvn-shader-compiler)
- [Switch Homebrew Development](https://github.com/devkitPro)