#include "bangladesh/bangladesh.hpp"

#include <iostream>
#include <cmath>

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

    image->clear(bd::Colors::bd_Green);

    while (window->pollEvents()) {
        window->present(*image);
    }

    return 0;
}