#include "ZCTestFramework.h"

#include "2d/ZCNode.h"
#include "base/ZCAutoreleasePool.h"
#include "base/ZCRenderer.h"
#include "base/ZCStd.h"

using namespace zocos;

namespace {
class RecordingNode final : public Node {
public:
    RecordingNode(int id, mstd::vector<int>& drawOrder) : _id(id), _drawOrder(drawOrder) {}

protected:
    void draw(Renderer&, const Mat4&) override { _drawOrder.push_back(_id); }

private:
    int _id{};
    mstd::vector<int>& _drawOrder;
};
} // namespace

ZC_TEST(node_local_z_order_places_negative_children_behind_parent) {
    mstd::vector<int> drawOrder;
    Renderer renderer;
    RecordingNode parent(0, drawOrder);
    RecordingNode frontFirst(3, drawOrder);
    RecordingNode backNear(2, drawOrder);
    RecordingNode frontLast(4, drawOrder);
    RecordingNode backFar(1, drawOrder);
    RecordingNode frontSameZ(5, drawOrder);

    parent.addChild(&frontFirst, 0);
    parent.addChild(&backNear, -1);
    parent.addChild(&frontLast, 1);
    backFar.setLocalZOrder(-2);
    parent.addChild(&backFar);
    parent.addChild(&frontSameZ, 0);

    parent.visit(renderer, Mat4::identity());

    ZC_CHECK_EQ(drawOrder.size(), static_cast<mstd::size_t>(6));
    const int expected[] = {1, 2, 0, 3, 5, 4};
    for (mstd::size_t i = 0; i < drawOrder.size(); ++i) {
        ZC_CHECK_EQ(drawOrder[i], expected[i]);
    }

    parent.removeAllChildren();
}

ZC_TEST(node_reorder_updates_z_order_and_same_z_arrival_order) {
    mstd::vector<int> drawOrder;
    Renderer renderer;
    RecordingNode parent(0, drawOrder);
    RecordingNode first(1, drawOrder);
    RecordingNode second(2, drawOrder);

    parent.addChild(&first, 0);
    parent.addChild(&second, 0);
    parent.reorderChild(&first, 0);
    parent.visit(renderer, Mat4::identity());

    ZC_CHECK_EQ(drawOrder.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK_EQ(drawOrder[0], 0);
    ZC_CHECK_EQ(drawOrder[1], 2);
    ZC_CHECK_EQ(drawOrder[2], 1);

    drawOrder.clear();
    first.setLocalZOrder(-1);
    ZC_CHECK_EQ(first.getLocalZOrder(), -1);
    parent.visit(renderer, Mat4::identity());

    ZC_CHECK_EQ(drawOrder.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK_EQ(drawOrder[0], 1);
    ZC_CHECK_EQ(drawOrder[1], 0);
    ZC_CHECK_EQ(drawOrder[2], 2);

    parent.removeAllChildren();
}

ZC_TEST(node_converts_points_across_nested_coordinate_spaces) {
    mstd::vector<int> drawOrder;
    RecordingNode parent(0, drawOrder);
    RecordingNode child(1, drawOrder);

    parent.setAnchorPoint({0.f, 0.f});
    parent.setPosition(10.f, 20.f);
    parent.setRotation(90.f);
    child.setAnchorPoint({0.f, 0.f});
    child.setPosition(5.f, 0.f);
    child.setScale({2.f, 3.f});
    parent.addChild(&child);

    const Vec2 parentPoint = child.getNodeToParentTransform().transformPoint({1.f, 2.f});
    ZC_CHECK_NEAR(parentPoint.x, 7.f, 1e-4);
    ZC_CHECK_NEAR(parentPoint.y, 6.f, 1e-4);

    const Vec2 worldPoint = child.convertToWorldSpace({1.f, 2.f});
    ZC_CHECK_NEAR(worldPoint.x, 4.f, 1e-4);
    ZC_CHECK_NEAR(worldPoint.y, 27.f, 1e-4);

    Vec2 restored;
    ZC_CHECK(child.convertToNodeSpace(worldPoint, restored));
    ZC_CHECK_NEAR(restored.x, 1.f, 1e-4);
    ZC_CHECK_NEAR(restored.y, 2.f, 1e-4);

    child.setScale({0.f, 1.f});
    ZC_CHECK(!child.convertToNodeSpace(worldPoint, restored));

    parent.removeAllChildren();
}

ZC_TEST(node_finds_and_removes_children_by_tag) {
    mstd::vector<int> drawOrder;
    RecordingNode parent(0, drawOrder);
    RecordingNode first(1, drawOrder);
    RecordingNode second(2, drawOrder);

    parent.addChild(&first, -1, 42);
    second.setTag(7);
    parent.addChild(&second);

    ZC_CHECK_EQ(first.getTag(), 42);
    ZC_CHECK_EQ(parent.getChildByTag(42), &first);
    ZC_CHECK_EQ(parent.getChildByTag(7), &second);
    ZC_CHECK_EQ(parent.getChildByTag(99), nullptr);

    parent.removeChildByTag(42);
    ZC_CHECK_EQ(first.getParent(), nullptr);
    ZC_CHECK_EQ(parent.getChildByTag(42), nullptr);
    ZC_CHECK_EQ(parent.getChildren().size(), static_cast<mstd::size_t>(1));

    second.removeFromParent();
    ZC_CHECK_EQ(second.getParent(), nullptr);
    ZC_CHECK(parent.getChildren().empty());
}

ZC_TEST(node_remove_child_handles_invalid_args_and_reentrant_on_exit) {
    class ReentrantExitNode final : public Node {
    public:
        Node* siblingToRemove{};
        Node* siblingToAdd{};
        Node* parentSeenInOnExit{};
        int onExitCalls{};

        void onExit() override {
            ++onExitCalls;
            parentSeenInOnExit = getParent();
            if (parentSeenInOnExit && siblingToRemove) {
                parentSeenInOnExit->removeChild(siblingToRemove);
            }
            if (parentSeenInOnExit && siblingToAdd) {
                parentSeenInOnExit->addChild(siblingToAdd);
            }
            Node::onExit();
        }
    };

    mstd::vector<int> drawOrder;
    RecordingNode parent(0, drawOrder);
    RecordingNode otherParent(10, drawOrder);
    RecordingNode foreignChild(11, drawOrder);
    RecordingNode sibling(1, drawOrder);
    RecordingNode replacement(2, drawOrder);
    ReentrantExitNode target;
    target.siblingToRemove = &sibling;
    target.siblingToAdd = &replacement;

    otherParent.addChild(&foreignChild);
    parent.addChild(&sibling);
    parent.addChild(&target);
    parent.onEnter();

    parent.removeChild(nullptr);
    parent.removeChild(&foreignChild);
    ZC_CHECK_EQ(foreignChild.getParent(), &otherParent);
    ZC_CHECK_EQ(parent.getChildren().size(), static_cast<mstd::size_t>(2));

    parent.removeChild(&target);
    ZC_CHECK_EQ(target.onExitCalls, 1);
    ZC_CHECK_EQ(target.parentSeenInOnExit, &parent);
    ZC_CHECK_EQ(target.getParent(), nullptr);
    ZC_CHECK_EQ(sibling.getParent(), nullptr);
    ZC_CHECK_EQ(replacement.getParent(), &parent);
    ZC_CHECK_EQ(parent.getChildren().size(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(parent.getChildren()[0], &replacement);

    parent.removeAllChildren();
    otherParent.removeAllChildren();
}

ZC_TEST(node_remove_all_children_handles_reentrant_on_exit_and_reparenting) {
    class ReentrantExitNode final : public Node {
    public:
        Node* childToAddOnParent{};
        Node* siblingToReparent{};
        Node* newParentForSibling{};

        void onExit() override {
            if (Node* parent = getParent()) {
                if (childToAddOnParent) {
                    parent->addChild(childToAddOnParent);
                }
            }
            if (newParentForSibling && siblingToReparent) {
                newParentForSibling->addChild(siblingToReparent);
            }
            Node::onExit();
        }
    };

    mstd::vector<int> drawOrder;
    RecordingNode parent(0, drawOrder);
    RecordingNode otherParent(10, drawOrder);
    RecordingNode addedDuringExit(1, drawOrder);
    RecordingNode reparentedSibling(2, drawOrder);
    ReentrantExitNode first;
    first.childToAddOnParent = &addedDuringExit;
    first.siblingToReparent = &reparentedSibling;
    first.newParentForSibling = &otherParent;

    parent.addChild(&first);
    parent.addChild(&reparentedSibling);
    parent.onEnter();
    otherParent.onEnter();

    parent.removeAllChildrenWithCleanup(true);

    ZC_CHECK_EQ(first.getParent(), nullptr);
    ZC_CHECK_EQ(first.getReferenceCount(), static_cast<unsigned int>(1));
    ZC_CHECK_EQ(addedDuringExit.getParent(), &parent);
    ZC_CHECK_EQ(parent.getChildren().size(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(parent.getChildren()[0], &addedDuringExit);
    ZC_CHECK_EQ(reparentedSibling.getParent(), &otherParent);
    ZC_CHECK_EQ(reparentedSibling.getReferenceCount(), static_cast<unsigned int>(2));
    ZC_CHECK_EQ(otherParent.getChildren().size(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(otherParent.getChildren()[0], &reparentedSibling);

    parent.removeAllChildren();
    otherParent.removeAllChildren();
    ZC_CHECK_EQ(reparentedSibling.getReferenceCount(), static_cast<unsigned int>(1));
}

ZC_TEST(node_update_tree_and_on_enter_tolerate_reentrant_child_mutation) {
    class MutatingChild final : public Node {
    public:
        Node* siblingToRemove{};
        Node* childToAddOnEnter{};
        Node* childToAddOnUpdate{};
        int enterCalls{};
        int updateCalls{};

        void onEnter() override {
            ++enterCalls;
            if (Node* parent = getParent()) {
                if (siblingToRemove && siblingToRemove->getParent() == parent) {
                    parent->removeChild(siblingToRemove);
                }
                if (childToAddOnEnter && !childToAddOnEnter->getParent()) {
                    parent->addChild(childToAddOnEnter);
                }
            }
            Node::onEnter();
        }

        void update(float) override {
            ++updateCalls;
            if (Node* parent = getParent()) {
                if (childToAddOnUpdate && !childToAddOnUpdate->getParent()) {
                    parent->addChild(childToAddOnUpdate);
                }
            }
        }
    };

    class CountingChild final : public Node {
    public:
        int enterCalls{};
        int updateCalls{};
        void onEnter() override {
            ++enterCalls;
            Node::onEnter();
        }
        void update(float) override { ++updateCalls; }
    };

    mstd::vector<int> drawOrder;
    RecordingNode parent(0, drawOrder);
    MutatingChild mutator;
    CountingChild removedSibling;
    CountingChild addedOnEnter;
    CountingChild addedOnUpdate;
    mutator.siblingToRemove = &removedSibling;
    mutator.childToAddOnEnter = &addedOnEnter;
    mutator.childToAddOnUpdate = &addedOnUpdate;

    parent.addChild(&mutator);
    parent.addChild(&removedSibling);
    parent.onEnter();

    ZC_CHECK_EQ(mutator.enterCalls, 1);
    ZC_CHECK_EQ(removedSibling.enterCalls, 0);
    ZC_CHECK_EQ(removedSibling.getParent(), nullptr);
    ZC_CHECK_EQ(addedOnEnter.enterCalls, 1);
    ZC_CHECK_EQ(addedOnEnter.getParent(), &parent);

    parent.updateTree(0.016f);
    ZC_CHECK_EQ(mutator.updateCalls, 1);
    ZC_CHECK_EQ(addedOnEnter.updateCalls, 1);
    ZC_CHECK_EQ(addedOnUpdate.getParent(), &parent);

    parent.removeAllChildren();
}

ZC_TEST(node_cascade_opacity_and_color_propagation) {
    AutoreleasePool pool("cascade pool");
    auto* root = Node::create();
    auto* mid = Node::create();
    auto* leaf = Node::create();

    root->setOpacity(0.5f);
    root->setColor({200, 100, 50, 255});
    mid->setOpacity(0.8f);
    mid->setColor({128, 255, 255, 255});
    leaf->setOpacity(0.5f);

    root->addChild(mid);
    mid->addChild(leaf);

    ZC_CHECK_NEAR(root->getDisplayedOpacity(), 0.5f, 1e-5);
    ZC_CHECK_NEAR(mid->getDisplayedOpacity(), 0.4f, 1e-5);
    ZC_CHECK_NEAR(leaf->getDisplayedOpacity(), 0.2f, 1e-5);
    ZC_CHECK_EQ(mid->getDisplayedColor().r, static_cast<mstd::uint8_t>(100));
    ZC_CHECK_EQ(mid->getDisplayedColor().g, static_cast<mstd::uint8_t>(100));
    ZC_CHECK_EQ(mid->getDisplayedColor().b, static_cast<mstd::uint8_t>(50));
    ZC_CHECK_EQ(leaf->getDisplayedColor(), mid->getDisplayedColor());

    // Disabling cascade on root isolates mid and leaf from root's opacity/color.
    root->setCascadeOpacityEnabled(false);
    root->setCascadeColorEnabled(false);
    ZC_CHECK_NEAR(root->getDisplayedOpacity(), 0.5f, 1e-5);
    ZC_CHECK_NEAR(mid->getDisplayedOpacity(), 0.8f, 1e-5);
    ZC_CHECK_NEAR(leaf->getDisplayedOpacity(), 0.4f, 1e-5);
    ZC_CHECK_EQ(mid->getDisplayedColor().r, static_cast<mstd::uint8_t>(128));
    ZC_CHECK_EQ(mid->getDisplayedColor().g, static_cast<mstd::uint8_t>(255));

    // Re-enabling cascade and mutating root propagates through the subtree.
    root->setCascadeOpacityEnabled(true);
    root->setCascadeColorEnabled(true);
    root->setOpacity(0.25f);
    ZC_CHECK_NEAR(leaf->getDisplayedOpacity(), 0.1f, 1e-5);

    // Detaching resets displayed opacity/color back to the child's own values.
    root->removeChild(mid);
    ZC_CHECK_NEAR(mid->getDisplayedOpacity(), 0.8f, 1e-5);
    ZC_CHECK_NEAR(leaf->getDisplayedOpacity(), 0.4f, 1e-5);
    ZC_CHECK_EQ(mid->getDisplayedColor().r, static_cast<mstd::uint8_t>(128));
}
