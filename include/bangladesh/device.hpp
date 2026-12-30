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

        std::string gpuName() const;

        bool pollEvents();

        //Move-only
        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;

        struct Impl;
    private:
        std::unique_ptr<Impl> impl;
        explicit Device(std::unique_ptr<Impl> impl);

        friend Impl& getImpl(Device& device);
    };
}

namespace bd = bangladesh;