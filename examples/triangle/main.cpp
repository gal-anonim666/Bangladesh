#include "bangladesh/bangladesh.hpp"

#include <iostream>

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

    while (window->pollEvents()) {
        window->clear(bd::Color::fromRGBA(0, 106, 78));
    }

    return 0;
}