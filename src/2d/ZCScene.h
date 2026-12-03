#pragma once

#include "2d/ZCNode.h"

namespace zocos {

class Renderer;

class Scene : public Node {
public:
    [[nodiscard]] static Scene* create();

    void render(Renderer& renderer);

protected:
    Scene() = default;
};

} // namespace zocos
