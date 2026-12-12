// Minimal spirv-val: validates one SPIR-V binary with the SPIRV-Tools validator.
// Default target env is SPIR-V 1.6 (universal), like upstream spirv-val. No directory recursion.
#include <spirv-tools/libspirv.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <vector>

#include "spv_cli_io.h"

namespace {

void PrintUsage(const char* prog) {
    std::printf(R"(%s - Validate a SPIR-V binary file (minimal build).

USAGE: %s [options] <path>

The SPIR-V binary is read from <path> ("-" is standard input).
Exit status is 0 when the module is valid and 1 otherwise; errors go to stderr.

Options:
  -h, --help                       Print this help.
  --version                        Display version information.
  --target-env <env>               Use validation rules from the specified environment:
                                   spv1.0 spv1.1 spv1.2 spv1.3 spv1.4 spv1.5 spv1.6
                                   vulkan1.0 vulkan1.1 vulkan1.1spv1.4 vulkan1.2 vulkan1.3 vulkan1.4
                                   opencl2.2 (and the other names spvParseTargetEnv knows)
  --relax-logical-pointer          Allow logical-addressing pointer returns/allocations.
  --relax-block-layout             Relaxed block layout rules.
  --uniform-buffer-standard-layout Uniform buffer standard layout.
  --scalar-block-layout            Scalar block layout rules.
  --workgroup-scalar-block-layout  Scalar block layout for Workgroup blocks.
  --skip-block-layout              Skip the block layout checks.
  --relax-struct-store             Allow stores between compatible struct types.
  --before-hlsl-legalization       Allow patterns fixed by spirv-opt legalization.
  --allow-localsizeid              Allow LocalSizeId where the environment forbids it.
  --allow-offset-texture-operand   Allow Offset texture operands.
  --allow-vulkan-32-bit-bitwise    Allow non-32-bit bitwise Base operands.
)", prog, prog);
}

int Run(int argc, char** argv) {
    const char* in_file = nullptr;
    spv_target_env env = SPV_ENV_UNIVERSAL_1_6;
    spvtools::ValidatorOptions options;

    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        if (a[0] != '-' || a[1] == '\0') {
            if (in_file) { std::fprintf(stderr, "error: More than one input file specified\n"); return 1; }
            in_file = a;
        } else if (!std::strcmp(a, "--help") || !std::strcmp(a, "-h")) {
            PrintUsage(argv[0]);
            return 0;
        } else if (!std::strcmp(a, "--version")) {
            std::printf("%s\n", spvSoftwareVersionDetailsString());
            return 0;
        } else if (!std::strcmp(a, "--target-env")) {
            if (i + 1 >= argc) { std::fprintf(stderr, "error: Missing argument to --target-env\n"); return 1; }
            const char* s = argv[++i];
            if (!spvParseTargetEnv(s, &env)) {
                std::fprintf(stderr, "error: Unrecognized target env: %s\n", s);
                return 1;
            }
        } else if (!std::strcmp(a, "--before-hlsl-legalization")) options.SetBeforeHlslLegalization(true);
        else if (!std::strcmp(a, "--relax-logical-pointer")) options.SetRelaxLogicalPointer(true);
        else if (!std::strcmp(a, "--relax-block-layout")) options.SetRelaxBlockLayout(true);
        else if (!std::strcmp(a, "--uniform-buffer-standard-layout")) options.SetUniformBufferStandardLayout(true);
        else if (!std::strcmp(a, "--scalar-block-layout")) options.SetScalarBlockLayout(true);
        else if (!std::strcmp(a, "--workgroup-scalar-block-layout")) options.SetWorkgroupScalarBlockLayout(true);
        else if (!std::strcmp(a, "--skip-block-layout")) options.SetSkipBlockLayout(true);
        else if (!std::strcmp(a, "--allow-localsizeid")) options.SetAllowLocalSizeId(true);
        else if (!std::strcmp(a, "--allow-offset-texture-operand")) options.SetAllowOffsetTextureOperand(true);
        else if (!std::strcmp(a, "--allow-vulkan-32-bit-bitwise")) options.SetAllowVulkan32BitBitwise(true);
        else if (!std::strcmp(a, "--relax-struct-store")) options.SetRelaxStructStore(true);
        else {
            std::fprintf(stderr, "error: unsupported option: %s\n", a);
            PrintUsage(argv[0]);
            return 1;
        }
    }

    std::vector<uint32_t> words;
    if (!spvcli::ReadBinaryFile(in_file, &words)) return 1;
    spvtools::SpirvTools tools(env);
    tools.SetMessageConsumer(spvcli::Consumer);
    return tools.Validate(words.data(), words.size(), options) ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return Run(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
    } catch (...) {
        std::fprintf(stderr, "error: unexpected exception\n");
    }
    return 1;
}
