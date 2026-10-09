#include "base/ZCPlatformFactory.h"
#include "platform/software/ZCSoftwareViewImpl.h"

namespace zocos {
mstd::unique_ptr<View> createDefaultView() { return mstd::make_unique<SoftwareViewImpl>(); }
mstd::unique_ptr<RenderDevice> createDefaultRenderDevice(View& view) {
    auto* presenter = dynamic_cast<PixelBufferPresenter*>(&view);
    return mstd::make_unique<SoftwareRenderDevice>(presenter);
}
} // namespace zocos
