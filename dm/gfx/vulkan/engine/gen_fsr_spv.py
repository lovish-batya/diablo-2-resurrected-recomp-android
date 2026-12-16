#!/usr/bin/env python3
"""Compile only the checked-in, testprobe FSR shaders into a generated header."""
import pathlib
import struct
import subprocess
import sys
import tempfile

glslc, source_dir, output = sys.argv[1:]
source_dir = pathlib.Path(source_dir)
arrays = []
with tempfile.TemporaryDirectory() as tmp:
    for name, shader in (("easu", "easu.comp"), ("rcas", "rcas.comp"),
                         ("easu_float", "prototype_float/easu.comp"),
                         ("rcas_float", "prototype_float/rcas.comp")):
        binary = pathlib.Path(tmp) / (name + ".spv")
        subprocess.run([glslc, "--target-env=vulkan1.1", "-O",
                        "-I" + str(source_dir), str(source_dir / shader),
                        "-o", str(binary)], check=True)
        data = binary.read_bytes()
        if len(data) % 4:
            raise ValueError("invalid SPIR-V size")
        words = struct.unpack("<%dI" % (len(data) // 4), data)
        if not words or words[0] != 0x07230203:
            raise ValueError("invalid SPIR-V magic")
        arrays.append("static const uint32_t xbg_fsr_%s_spv[] = {\n%s\n};\n" %
                      (name, "\n".join(",".join("0x%08xu" % w for w in words[i:i+8]) + ","
                                       for i in range(0, len(words), 8))))
pathlib.Path(output).write_text("#pragma once\n#include <stdint.h>\n" + "".join(arrays))
