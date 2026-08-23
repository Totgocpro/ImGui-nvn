#!/usr/bin/env python3
"""
Compile ImGui shaders using nvn-shader-compiler and create:
  - imgui-new.bin (binary format)
"""

import os
import sys
import struct
import subprocess
import tempfile
import argparse
import shutil

def parse_args():
    parser = argparse.ArgumentParser(description="Compile ImGui shaders for NVN backend")
    parser.add_argument("--nvn-compiler-dir", required=True,
                        help="Path to nvn-shader-compiler directory containing glslc.elf and compile_shader.py")
    parser.add_argument("--vsh-source", required=True,
                        help="Path to vertex shader source (.glsl)")
    parser.add_argument("--fsh-source", required=True,
                        help="Path to fragment shader source (.glsl)")
    parser.add_argument("--output-bin", help="Output path for imgui.bin binary format")
    parser.add_argument("--output-header", help="Output path for C header with embedded binary")
    parser.add_argument("--opt-level", default="default", choices=["default", "none"],
                        help="Optimization level (default: %(default)s)")
    parser.add_argument("--language", default="glsl", choices=["glsl", "gles"],
                        help="Shader language (default: %(default)s)")

    args = parser.parse_args()

    if not args.output_bin and not args.output_header:
        parser.error("At least one of --output-bin or --output-header is required")

    return args

def run_compile_shader(nvn_dir, vsh_source, fsh_source, output_blob_path, opt_level, language):
    """Run compile_shader.py to compile both shaders and output GLSLCoutput blob"""
    glslc_elf = os.path.join(nvn_dir, "glslc.elf")
    compile_script = os.path.join(nvn_dir, "compile_shader.py")

    if not os.path.isfile(glslc_elf):
        raise FileNotFoundError(f"glslc.elf not found in {nvn_dir}")
    if not os.path.isfile(compile_script):
        raise FileNotFoundError(f"compile_shader.py not found in {nvn_dir}")

    shader_spec = f"{vsh_source}:vertex;{fsh_source}:fragment"

    cmd = [
        sys.executable,
        compile_script,
        glslc_elf,
        shader_spec,
        "--no-glsl-separable",
        "-o", output_blob_path,
        "--output-thin-gpu-binaries",
        "--language", language,
        "--opt-level", opt_level,
    ]

    print(f"Running: {' '.join(cmd)}")
    result = subprocess.run(cmd, cwd=nvn_dir, capture_output=True, text=True)

    if result.returncode != 0:
        print("Compilation failed:")
        print(result.stdout)
        print(result.stderr)
        raise RuntimeError("Shader compilation failed")

    print("Compilation successful!")
    print(result.stdout)

def parse_glslc_output(blob, nvn_dir):
    """Parse GLSLCoutput blob using glslc_structs from nvn-shader-compiler"""
    # Add nvn-shader-compiler/nx_emu to sys.path for imports
    nx_emu_path = os.path.join(nvn_dir, "nx_emu")
    if nx_emu_path not in sys.path:
        sys.path.insert(0, nx_emu_path)

    import glslc_structs as gs
    return gs.parse_glslc_output(blob)

def create_imgui_bin(parsed_output, output_path):
    """Convert parsed GLSLCoutput to imgui.bin format and write to file"""
    # Extract GPU_CODE sections
    gpu_code_sections = [s for s in parsed_output['sections'] if s['type'] == gs.GLSLC_SECTION_TYPE_GPU_CODE]

    if len(gpu_code_sections) != 2:
        raise ValueError(f"Expected 2 GPU_CODE sections, got {len(gpu_code_sections)}")

    # Find vertex and fragment sections
    vert_section = frag_section = None
    for s in gpu_code_sections:
        if s['stage'] == gs.NVN_SHADER_STAGE_VERTEX:
            vert_section = s
        elif s['stage'] == gs.NVN_SHADER_STAGE_FRAGMENT:
            frag_section = s

    if not vert_section or not frag_section:
        raise ValueError("Could not find both vertex and fragment sections")

    print(f"Vertex: control={len(vert_section['control'])} bytes, code={len(vert_section['code'])} bytes")
    print(f"Fragment: control={len(frag_section['control'])} bytes, code={len(frag_section['code'])} bytes")

    # Build the imgui.bin format
    # Header (16 bytes): 4 x u32 little-endian
    #   [0] -> mFragmentControlOffset
    #   [1] -> mVertexControlOffset
    #   [2] -> mFragmentDataOffset
    #   [3] -> mVertexDataOffset

    cur_pos = 0x10  # after header

    # Fragment control
    frag_control_offset = cur_pos
    frag_control_size = len(frag_section['control'])
    cur_pos = (cur_pos + frag_control_size + 0xFF) & ~0xFF  # align to 0x100

    # Vertex control
    vert_control_offset = cur_pos
    vert_control_size = len(vert_section['control'])
    cur_pos = (cur_pos + vert_control_size + 0xFF) & ~0xFF

    # Fragment data
    frag_data_offset = cur_pos
    frag_data_size = len(frag_section['code'])
    cur_pos = frag_data_offset + frag_data_size
    cur_pos = (cur_pos + 0xFF) & ~0xFF

    # Vertex data
    vert_data_offset = cur_pos
    vert_data_size = len(vert_section['code'])
    cur_pos = (cur_pos + vert_data_size + 0xFF) & ~0xFF

    total_size = (cur_pos + 0xFFF) & ~0xFFF  # align to 0x1000

    print(f"Offsets: frag_control={frag_control_offset:#x}, vert_control={vert_control_offset:#x}")
    print(f"Offsets: frag_data={frag_data_offset:#x}, vert_data={vert_data_offset:#x}")
    print(f"Total size: {total_size:#x} ({total_size} bytes)")

    # Create binary and write header
    binary = bytearray(total_size)
    struct.pack_into('<IIII', binary, 0,
        frag_control_offset,
        vert_control_offset,
        frag_data_offset,
        vert_data_offset
    )

    # Write sections
    binary[frag_control_offset:frag_control_offset + frag_control_size] = frag_section['control']
    binary[vert_control_offset:vert_control_offset + vert_control_size] = vert_section['control']
    binary[frag_data_offset:frag_data_offset + frag_data_size] = frag_section['code']
    binary[vert_data_offset:vert_data_offset + vert_data_size] = vert_section['code']

    with open(output_path, 'wb') as f:
        f.write(binary)

    print(f"Written {output_path} ({total_size} bytes)")
    return binary

def write_header(binary_data, output_path):
    """Write a C header file containing the binary as a byte array"""
    with open(output_path, 'w') as f:
        f.write("// Auto-generated by compile_shaders.py\n")
        f.write("#pragma once\n\n")
        f.write("static const unsigned char imgui_shader_bin[] = {\n    ")
        for i, byte in enumerate(binary_data):
            f.write(f"0x{byte:02x},")
            if (i + 1) % 12 == 0:
                f.write("\n    ")
            else:
                f.write(" ")
        f.write("\n};\n")
        f.write(f"static const size_t imgui_shader_bin_size = sizeof(imgui_shader_bin);\n")

    print(f"Written {output_path}")

def main():
    args = parse_args()

    # Create temp file for GLSLCoutput
    with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as tmp:
        temp_blob = tmp.name

    try:
        # Step 1: Compile shaders
        run_compile_shader(
            nvn_dir=args.nvn_compiler_dir,
            vsh_source=args.vsh_source,
            fsh_source=args.fsh_source,
            output_blob_path=temp_blob,
            opt_level=args.opt_level,
            language=args.language
        )

        # Step 2: Read and parse GLSLCoutput
        with open(temp_blob, 'rb') as f:
            glslc_output = f.read()

        parsed = parse_glslc_output(glslc_output, args.nvn_compiler_dir)
        print(f"Parsed GLSLCoutput: magic={parsed['magic']:#x}, size={parsed['size']}, numSections={parsed['numSections']}")

        # Step 3: Convert to binary format
        binary = create_imgui_bin(parsed, args.output_bin) if args.output_bin else None

        # Step 4: Write header if requested
        if args.output_header:
            if binary is None:
                # We need binary data; if output_bin not given, generate it in memory
                binary = create_imgui_bin(parsed, None)  # create_imgui_bin returns binary, but needs path for writing
                # Actually, create_imgui_bin writes to file if output_path is not None.
                # We'll refactor slightly below or just write to a temporary file.
                # Better: call create_imgui_bin with a temp file, then read it back.
                with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as tmp_bin:
                    bin_path = tmp_bin.name
                binary = create_imgui_bin(parsed, bin_path)
                with open(bin_path, 'rb') as f:
                    binary = f.read()
                os.unlink(bin_path)
            write_header(binary, args.output_header)

        print("Done!")

    finally:
        if os.path.exists(temp_blob):
            os.unlink(temp_blob)

if __name__ == "__main__":
    main()