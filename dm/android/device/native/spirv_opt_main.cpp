// Minimal spirv-opt: only --trim-capabilities, built on the public SPIRV-Tools optimizer API.
// Defaults match upstream spirv-opt: target env SPIR-V 1.6 (universal), input validated first,
// default validator limits, bindings not preserved.
#include <spirv-tools/libspirv.hpp>
#include <spirv-tools/optimizer.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <vector>

#include "spv_cli_io.h"

namespace {

void PrintUsage(const char* prog) {
    std::printf(R"(%s - Optimize a SPIR-V binary file (minimal build: trim-capabilities only).

USAGE: %s [options] <input> -o <output>

The SPIR-V binary is read from <input> ("-" is standard input).
The result is written to <output> ("-" is standard output). Nothing is written when the run fails.

Options (the subset of upstream spirv-opt this build supports):
  --trim-capabilities
               Remove the capabilities and extensions the module does not use.
  -o <file>    Set the output filename (required).
  --skip-validation
               Do not validate the input before optimizing.
  --preserve-bindings
               Do not remove resource bindings.
  --preserve-spec-constants
               Do not remove specialization constants.
  --max-id-bound=<n>
               Set the maximum value for the id bound (at least 0x3FFFFF).
  --target-env=<env>
               Target environment, e.g. spv1.6 (default), vulkan1.1, vulkan1.3.
  --version    Display version information.
  -h, --help   Print this help.
)", prog, prog);
}

bool WriteBinaryFile(const char* path, const std::vector<uint32_t>& words) {
    bool to_stdout = std::strcmp(path, "-") == 0;
    FILE* f = to_stdout ? stdout : std::fopen(path, "wb");
    if (!f) {
        std::fprintf(stderr, "error: cannot open output file: '%s'\n", path);
        return false;
    }
    bool ok = words.empty() || std::fwrite(words.data(), sizeof(uint32_t), words.size(), f) == words.size();
    if (to_stdout) ok = (std::fflush(f) == 0) && ok;
    else ok = (std::fclose(f) == 0) && ok;
    if (!ok) std::fprintf(stderr, "error: failed to write output file: '%s'\n", path);
    return ok;
}

int Run(int argc, char** argv) {
    const char* in_file = nullptr;
    const char* out_file = nullptr;
    bool trim = false;
    spv_target_env env = SPV_ENV_UNIVERSAL_1_6;
    spvtools::ValidatorOptions validator_options;
    spvtools::OptimizerOptions options;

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
        } else if (!std::strcmp(a, "-o")) {
            if (out_file || i + 1 >= argc) { PrintUsage(argv[0]); return 1; }
            out_file = argv[++i];
        } else if (!std::strcmp(a, "--trim-capabilities")) {
            trim = true;
        } else if (!std::strcmp(a, "--skip-validation")) {
            options.set_run_validator(false);
        } else if (!std::strcmp(a, "--preserve-bindings")) {
            options.set_preserve_bindings(true);
        } else if (!std::strcmp(a, "--preserve-spec-constants")) {
            options.set_preserve_spec_constants(true);
        } else if (!std::strncmp(a, "--max-id-bound=", 15)) {
            uint32_t bound = static_cast<uint32_t>(std::atoi(a + 15));
            if (bound < 0x3FFFFF) { std::fprintf(stderr, "error: The max id bound must be at least 0x3FFFFF\n"); return 1; }
            options.set_max_id_bound(bound);
            validator_options.SetUniversalLimit(spv_validator_limit_max_id_bound, bound);
        } else if (!std::strncmp(a, "--target-env=", 13)) {
            if (!spvParseTargetEnv(a + 13, &env)) {
                std::fprintf(stderr, "error: Invalid value passed to --target-env\n");
                return 1;
            }
        } else {
            std::fprintf(stderr, "error: unsupported option: %s (this minimal spirv-opt only supports --trim-capabilities; see --help)\n", a);
            return 1;
        }
    }
    options.set_validator_options(validator_options);

    if (!out_file) { std::fprintf(stderr, "error: -o required\n"); return 1; }
    std::vector<uint32_t> binary;
    if (!spvcli::ReadBinaryFile(in_file, &binary)) return 1;

    spvtools::Optimizer optimizer(env);
    optimizer.SetMessageConsumer(spvcli::Consumer);
    if (trim) optimizer.RegisterPass(spvtools::CreateTrimCapabilitiesPass());

    std::vector<uint32_t> result;
    if (!optimizer.Run(binary.data(), binary.size(), &result, options)) {
        std::fprintf(stderr, "error: optimization failed\n");
        return 1;
    }
    return WriteBinaryFile(out_file, result) ? 0 : 1;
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
