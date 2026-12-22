#include "bangladesh/device.hpp"

#include <iostream>

int main() {

    auto device = bd::Device::create({ .enableWindowing = false });
    if (!device) {
        std::cerr << "Nie udalo sie uruchomic GPU: " << device.error() << "\n";
        return 1;
    }

    std::cout << "GPU: [" << device->gpuName() << "]\n";
    return 0;
}