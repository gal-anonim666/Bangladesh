#pragma once
#include <memory>
#include <string>
#include <expected>

namespace bangladesh {

    struct DeviceDesc {
        bool enableWindowing = true;
    };

    class Device {
    public:
        static std::expected<Device, std::string> create(const DeviceDesc& desc = {});
        ~Device();

        //Move-only
        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;

        std::string gpuName() const;

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
        explicit Device(std::unique_ptr<Impl> impl);
    };
}

namespace bd = bangladesh;