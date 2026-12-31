#include "studio/view/backdrop_blur.h"

#include <algorithm>
#include <utility>

namespace boron::studio {

BackdropBlur::BackdropBlur(SDL_GPUDevice* device) : device_(device) {
    if (!device_) return;
    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler_ = SDL_CreateGPUSampler(device_, &si);
}

BackdropBlur::~BackdropBlur() {
    Release();
    if (sampler_) SDL_ReleaseGPUSampler(device_, sampler_);
}

void BackdropBlur::Release() {
    for (auto*& step : steps_) {
        if (step) SDL_ReleaseGPUTexture(device_, step);
        step = nullptr;
    }
}

ImTextureID BackdropBlur::Texture(Uint32 width, Uint32 height) {
    if (!device_ || !sampler_ || !width || !height) return 0;
    if (width != width_ || height != height_) {
        Release();
        width_ = width;
        height_ = height;
        for (size_t i = 0; i < kSteps; ++i) {
            SDL_GPUTextureCreateInfo ti{};
            ti.type = SDL_GPU_TEXTURETYPE_2D;
            ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            ti.width = std::max(1u, width >> (i + 1));
            ti.height = std::max(1u, height >> (i + 1));
            ti.layer_count_or_depth = 1;
            ti.num_levels = 1;
            ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
            steps_[i] = SDL_CreateGPUTexture(device_, &ti);
        }
        binding_ = {steps_[kResult], sampler_};
    }
    if (std::any_of(steps_.begin(), steps_.end(), [](const auto* step) { return !step; })) return 0;
    wanted_ = true;
    return reinterpret_cast<ImTextureID>(&binding_);
}

void BackdropBlur::Render(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* picture) {
    if (!std::exchange(wanted_, false) || !picture) return;
    const auto copy = [&](SDL_GPUTexture* from, Uint32 w, Uint32 h, size_t to) {
        SDL_GPUBlitInfo blit{};
        blit.source.texture = from;
        blit.source.w = w;
        blit.source.h = h;
        blit.destination.texture = steps_[to];
        blit.destination.w = std::max(1u, width_ >> (to + 1));
        blit.destination.h = std::max(1u, height_ >> (to + 1));
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
        blit.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &blit);
    };
    const auto between = [&](size_t from, size_t to) {
        copy(steps_[from], std::max(1u, width_ >> (from + 1)), std::max(1u, height_ >> (from + 1)), to);
    };
    copy(picture, width_, height_, 0);
    for (size_t i = 1; i < kSteps; ++i) between(i - 1, i);
    for (size_t i = kSteps - 1; i > kResult; --i) between(i, i - 1);
}

}  // namespace boron::studio
