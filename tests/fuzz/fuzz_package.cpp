#include <openxml/c/openxml_abi.h>

#include <cstddef>
#include <cstdint>

namespace {

openxml_env_t* SharedEnv() noexcept {
    static openxml_env_t* env = []() noexcept -> openxml_env_t* {
        openxml_env_options_t opts{};
        opts.hdr.struct_size = sizeof(opts);
        opts.present_bits[0] = (UINT64_C(1) << 7) - 1;
        opts.shared_baseline = 8u << 20;
        opts.private_chunks = 8u << 20;
        opts.undo = 4u << 20;
        opts.staging = 16u << 20;
        opts.decompress = 16u << 20;
        opts.pinned_views = 4u << 20;
        opts.blob_leases = 4u << 20;
        openxml_env_t* created = nullptr;
        if (openxml_env_create(&opts, &created) != OPENXML_OK) {
            return nullptr;
        }
        return created;
    }();
    return env;
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    openxml_env_t* env = SharedEnv();
    if (!env || !data) {
        return 0;
    }
    (void)openxml_package_validate(env, data, size);
    return 0;
}
