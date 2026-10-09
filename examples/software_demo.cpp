#include "2d/ZCLabel.h"
#include "2d/ZCSprite.h"
#include "base/ZCDirector.h"
#include "base/ZCRef.h"
#include "ui/UIButton.h"
#include "platform/ZCFileUtils.h"
#include <Windows.h>
#if defined(ZOCOS_DEMO_SOFTWARE)
#include "platform/software/ZCSoftwareRenderDevice.h"
#endif

using namespace zocos;

// Exactly the same scene is used with SOFTWARE, OPENGL, or VULKAN.
int main(int argc, char** argv) {
    // Desktop launches do not promise the repository as working directory.
    // Find the assets CMake copied next to the executable before creating UI.
    wchar_t modulePath[32768];
    const DWORD length = GetModuleFileNameW(nullptr, modulePath, 32768);
    if (length && length < 32768) {
        const int bytes =
            WideCharToMultiByte(CP_UTF8, 0, modulePath, length, nullptr, 0, nullptr, nullptr);
        mstd::string path;
        path.resize(bytes);
        WideCharToMultiByte(CP_UTF8, 0, modulePath, length, path.data(), bytes, nullptr, nullptr);
        auto& files = FileUtils::getInstance();
        files.addSearchPath(files.parentPath(path), true);
    }
    int frameLimit = 0;
    bool selfTest = false;
    const char* snapshotPath = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (mstd::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            for (const char* c = argv[++i]; *c >= '0' && *c <= '9' && frameLimit < 1000000; ++c)
                frameLimit = frameLimit * 10 + *c - '0';
        } else if (mstd::strcmp(argv[i], "--self-test") == 0) {
            selfTest = true;
        } else if (mstd::strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            snapshotPath = argv[++i];
        } else {
            mstd::fprintf(
                stderr, "Usage: zocos_demo [--frames N] [--self-test] [--snapshot software.ppm]\n");
            return 64;
        }
    }
    if ((selfTest || snapshotPath) && !frameLimit)
        frameLimit = 60;
    auto& director = Director::getInstance();
    if (!director.init(800, 600, "zocos - CPU / GPU comparison")) {
        mstd::fprintf(stderr, "Demo: failed to initialize host window or rendering backend\n");
        return 1;
    }
    auto* scene = Scene::create();
    auto* background = Sprite::create(director);
    background->initWithCheckerboard();
    background->setPosition(400, 320);
    background->setScale({5.f, 4.f});
    background->setOpacity(0.6f);
    scene->addChild(background);

    auto* moving = Sprite::create(director);
    moving->initWithCheckerboard();
    moving->setPosition(400, 320);
    moving->setScale(3.f);
    moving->setOpacity(0.65f);
    scene->addChild(moving);
    auto* title = Label::createWithTTF(director, "Software pixels / shared engine scene",
                                       "fonts/NotoSans-Regular.ttf", 26);
    if (!title) {
        mstd::fprintf(stderr,
                      "Demo: failed to load fonts/NotoSans-Regular.ttf next to executable\n");
        director.shutdown();
        return 2;
    }
    title->setPosition(400, 550);
    scene->addChild(title);
    auto* status =
        Label::createWithTTF(director, "Click to pause rotation", "fonts/NotoSans-Regular.ttf", 22);
    status->setPosition(400, 100);
    scene->addChild(status);
    auto* button = ui::Button::create(director, "Pause / Resume");
    button->setPosition(400, 165);
    button->setContentSize({220, 52});
    button->setTitleFontName("fonts/NotoSans-Regular.ttf");
    scene->addChild(button);
    bool paused = false;
    button->addEventListener([&](ui::Widget&) {
        paused = !paused;
        status->setString(paused ? "Paused - click to resume" : "Rotating with alpha blend");
    });
    director.runWithScene(scene);
    int frames = 0;
    int failures = 0;
    float angle = 20.f;
    while (!frameLimit || frames < frameLimit) {
        if (!paused)
            angle += 0.35f;
        moving->setRotation(angle);
        if (!director.mainLoop())
            break;
        ++frames;
        if (selfTest && (frames == 20 || frames == 40)) {
            // Exercise the actual widget's engine input path, without injecting
            // OS input into the user's desktop. Manual input remains available.
            auto& input = static_cast<ViewDelegate&>(director);
            input.onViewMouseButtonEvent(0, 0, true, 400, 165);
            input.onViewMouseButtonEvent(0, 0, false, 400, 165);
            if (paused != (frames == 20))
                ++failures;
        }
#if defined(ZOCOS_DEMO_SOFTWARE)
        if (selfTest && frames == 30) {
            const auto buffer =
                static_cast<SoftwareRenderDevice*>(director.getRenderDevice())->getOutputBuffer();
            const auto* center = buffer.pixels + 280 * buffer.rowPitchBytes + 400 * 4;
            if (center[0] == 31 && center[1] == 31 && center[2] == 38)
                ++failures;
        }
        if (snapshotPath && frames == 30) {
            auto* device = static_cast<SoftwareRenderDevice*>(director.getRenderDevice());
            const auto buffer = device->getOutputBuffer();
            mstd::string ppm = "P6\n" + mstd::to_string(buffer.width) + " " +
                               mstd::to_string(buffer.height) + "\n255\n";
            for (int y = 0; y < buffer.height; ++y) {
                const auto* row = buffer.pixels + y * buffer.rowPitchBytes;
                for (int x = 0; x < buffer.width; ++x)
                    ppm.append(reinterpret_cast<const char*>(row + x * 4), 3);
            }
            if (!FileUtils::getInstance().writeStringToFile(ppm, snapshotPath))
                ++failures;
        }
#else
        if (snapshotPath) {
            mstd::fprintf(stderr, "--snapshot requires the SOFTWARE backend\n");
            ++failures;
            break;
        }
#endif
        Sleep(16); // Host demo pacing; core and software renderer have no clock dependency.
    }
    director.shutdown();
    mstd::fprintf(stdout, "Demo: clean shutdown after %d frames\n", frames);
    if (selfTest) {
        if (frames < 40)
            ++failures;
        mstd::fprintf(stdout, "Demo: button pause/resume self-test %s\n",
                      failures ? "FAILED" : "passed");
    }
    return Ref::getLiveCount() == 0 && !failures ? 0 : 3;
}
