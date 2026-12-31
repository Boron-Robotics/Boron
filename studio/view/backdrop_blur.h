#pragma once

#include <SDL3/SDL_gpu.h>
#include <imgui.h>

#include <array>

namespace boron::studio {

// A blurred copy of a picture, for glass panels on top of it: made smaller step by step and then larger again.
// Costs nothing in a frame in which nobody asks for it. With a null device every call is a no-op.
class BackdropBlur {
public:
    explicit BackdropBlur(SDL_GPUDevice* device);
    ~BackdropBlur();
    BackdropBlur(const BackdropBlur&) = delete;
    BackdropBlur& operator=(const BackdropBlur&) = delete;

    // Asks for the copy of a picture of this size in this frame. For ImGui; zero without a device.
    ImTextureID Texture(Uint32 width, Uint32 height);
    // Makes it, after `picture` was drawn and before the interface is.
    void Render(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* picture);

private:
    static constexpr size_t kSteps = 5;   // each half as large as the one before
    static constexpr size_t kResult = 1;  // the one that is shown

    void Release();

    SDL_GPUDevice* device_;
    SDL_GPUSampler* sampler_ = nullptr;
    std::array<SDL_GPUTexture*, kSteps> steps_{};
    SDL_GPUTextureSamplerBinding binding_{};
    Uint32 width_ = 0, height_ = 0;
    bool wanted_ = false;
};

}  // namespace boron::studio
