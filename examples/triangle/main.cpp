#include "bangladesh/bangladesh.hpp"

#include <iostream>
#include <cmath>
#include <chrono>

int main() {

    auto device = bd::Device::create();
    if (!device) {
        std::cerr << "Nie udalo sie uruchomic GPU: " << device.error() << "\n";
        return 1;
    }

    std::cout << "GPU: [" << device->gpuName() << "]\n";

    auto window = bd::Window::create(*device, { .name = "My first window" });
    if (!window) {
        std::cerr << "Nie udało się uruchomić okna: " << window.error() << "\n";
        return 1;
    }

    auto image = bd::Image::create(*device, {});
    if (!image) {
        std::cerr << "nie udało się stworzyć obrazu: " << image.error() << "\n";
        return 1;
    }

    auto compute = bd::ComputePipeline::create(*device, { .shaderPath = "shaders/test.comp", .pushConstantSize = sizeof(float) });
    if (!compute) {
        std::cerr << "nie udało się stworzyć compute pipeline: " << compute.error() << "\n";
        return 1;
    }

    auto start = std::chrono::steady_clock::now();

    while (window->pollEvents()) {
        uint32_t gx = ((*image).width() + 15) / 16;
        uint32_t gy = ((*image).height() + 15) / 16;
        float time = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        compute->dispatch(*image, gx, gy, time);
        window->present(*image);
    }

    return 0;
}