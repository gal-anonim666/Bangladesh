#include "bangladesh/bangladesh.hpp"

#include <iostream>
#include <array>

int main() {

    struct DrawParams {
        bd::Vec2 mouseUV;
        int draw;
    };

    auto device = bd::Device::create();
    if (!device) {
        std::cerr << "Nie udalo sie uruchomic GPU: " << device.error() << "\n";
        return 1;
    }

    std::cout << "GPU: [" << device->gpuName() << "]\n";

    auto window = bd::Window::create(*device, { .name = "Conway's Game of Life" });
    if (!window) {
        std::cerr << "Nie udało się uruchomić okna: " << window.error() << "\n";
        return 1;
    }

    auto imageA = bd::Image::create(*device, {.width = 256, .height = 256});
    if (!imageA) {
        std::cerr << "nie udało się stworzyć obrazu A: " << imageA.error() << "\n";
        return 1;
    }

    auto imageB = bd::Image::create(*device, { .width = 256, .height = 256 });
    if (!imageB) {
        std::cerr << "nie udało się stworzyć obrazu B: " << imageB.error() << "\n";
        return 1;
    }

    auto draw = bd::ComputePipeline::create(*device, { .shaderPath = "shaders/draw.comp", .pushConstantSize = sizeof(DrawParams) });
    if (!draw) {
        std::cerr << "nie udało się stworzyć compute pipeline DRAW: " << draw.error() << "\n";
        return 1;
    }

    auto play = bd::ComputePipeline::create(*device, { .shaderPath = "shaders/play.comp", .imageCount = 2});
    if (!play) {
        std::cerr << "nie udało się stworzyć compute pipeline PLAY: " << play.error() << "\n";
        return 1;
    }

    enum State {DRAW, PLAY, STOP};
    State state = DRAW;
    bool imgA = false;
    imageA->clear(bd::Colors::Black);
    while (window->pollEvents()) {
        switch (state) {
        case STOP:
            if (window->isKeyPressed(bd::Key::Space)) {
                state = PLAY;
            }
            window->present(imgA ? *imageA : *imageB);
            break;
        case DRAW:
            if (window->isMouseDown(bd::MouseButton::Left)) {
                uint32_t gx = ((*imageA).width() + 15) / 16;
                uint32_t gy = ((*imageA).height() + 15) / 16;
                DrawParams params = { window->mousePosNormalized(), true };
                draw->dispatch(*imageA, gx, gy, params);
            }
            else if (window->isMouseDown(bd::MouseButton::Right)) {
                uint32_t gx = ((*imageA).width() + 15) / 16;
                uint32_t gy = ((*imageA).height() + 15) / 16;
                DrawParams params = { window->mousePosNormalized(), false };
                draw->dispatch(*imageA, gx, gy, params);
            }
            if (window->isKeyPressed(bd::Key::Space)) {
                state = PLAY;
            }
            if (window->isKeyPressed(bd::Key::Escape)) {
                imageA->clear(bd::Colors::Black);
            }
            window->present(*imageA);
            break;
        case PLAY:
            uint32_t gx = ((*imageA).width() + 15) / 16;
            uint32_t gy = ((*imageA).height() + 15) / 16;
            if (imgA) {
                std::array<bd::Image*, 2> imgs = { &*imageB, &*imageA };
                play->dispatch(imgs, gx, gy);

                if (window->isMouseDown(bd::MouseButton::Left)) {
                    uint32_t gx = ((*imageA).width() + 15) / 16;
                    uint32_t gy = ((*imageA).height() + 15) / 16;
                    DrawParams params = { window->mousePosNormalized(), 1 };
                    draw->dispatch(*imageA, gx, gy, params);
                }
                else if (window->isMouseDown(bd::MouseButton::Right)) {
                    uint32_t gx = ((*imageA).width() + 15) / 16;
                    uint32_t gy = ((*imageA).height() + 15) / 16;
                    DrawParams params = { window->mousePosNormalized(), 0 };
                    draw->dispatch(*imageA, gx, gy, params);
                }

                window->present(*imageA);
            }
            else {
                std::array<bd::Image*, 2> imgs = { &*imageA, &*imageB };
                play->dispatch(imgs, gx, gy);

                if (window->isMouseDown(bd::MouseButton::Left)) {
                    uint32_t gx = ((*imageB).width() + 15) / 16;
                    uint32_t gy = ((*imageB).height() + 15) / 16;
                    DrawParams params = { window->mousePosNormalized(), 1 };
                    draw->dispatch(*imageB, gx, gy, params);
                }
                else if (window->isMouseDown(bd::MouseButton::Right)) {
                    uint32_t gx = ((*imageB).width() + 15) / 16;
                    uint32_t gy = ((*imageB).height() + 15) / 16;
                    DrawParams params = { window->mousePosNormalized(), 0 };
                    draw->dispatch(*imageB, gx, gy, params);
                }

                window->present(*imageB);
            }
            if (window->isKeyPressed(bd::Key::Space)) {
                state = STOP;
            }
            if (window->isKeyPressed(bd::Key::Escape)) {
                state = DRAW;
                imgA = false;
                imageA->clear(bd::Colors::Black);
                break;
            }
            imgA = !imgA;
            break;
        }
    }

	return 0;
}