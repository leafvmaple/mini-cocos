#include "ZCTestFramework.h"

#include "2d/ZCScene.h"
#include "base/ZCAction.h"
#include "base/ZCAutoreleasePool.h"
#include "2d/ZCClippingNode.h"
#include "base/ZCDirector.h"
#include "base/ZCEvent.h"
#include "base/ZCEventListener.h"
#include "ui/UIWidget.h"

using namespace zocos;

namespace {
class RecordingScene final : public Scene {
public:
    void onEnter() override {
        ++enterCount;
        Scene::onEnter();
    }

    void onExit() override {
        ++exitCount;
        Scene::onExit();
    }

    void onEnterTransitionDidFinish() override {
        ++enterTransitionFinishedCount;
        Scene::onEnterTransitionDidFinish();
    }

    void onExitTransitionDidStart() override {
        ++exitTransitionStartedCount;
        Scene::onExitTransitionDidStart();
    }

    void cleanup() override {
        ++cleanupCount;
        Scene::cleanup();
    }

    int enterCount{};
    int exitCount{};
    int enterTransitionFinishedCount{};
    int exitTransitionStartedCount{};
    int cleanupCount{};
};

class CountingAction final : public Action {
public:
    explicit CountingAction(int& steps) : _steps(steps) {}

    void step(float) override { ++_steps; }
    bool isDone() const override { return false; }

private:
    int& _steps;
};

class RemovingWidget final : public ui::Widget {
public:
    explicit RemovingWidget(bool& destroyed) : _destroyed(destroyed) {}
    ~RemovingWidget() override { _destroyed = true; }

private:
    bool& _destroyed;
};

class TrackingWidget final : public ui::Widget {
public:
    bool pressed() const { return isPressed(); }
    const mstd::vector<bool>& pressStates() const { return _pressStates; }

protected:
    void onPressStateChanged(bool pressed) override { _pressStates.push_back(pressed); }

private:
    mstd::vector<bool> _pressStates;
};
} // namespace

ZC_TEST(director_scene_stack_pauses_resumes_and_cleans_scenes) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* root = new RecordingScene();
    auto* middle = new RecordingScene();
    auto* top = new RecordingScene();
    auto* replacement = new RecordingScene();
    int scheduleCalls = 0;
    int actionSteps = 0;

    director.runWithScene(root);
    ZC_CHECK_EQ(root->enterTransitionFinishedCount, 1);
    root->schedule("tick", [&](float) { ++scheduleCalls; });
    auto* action = new CountingAction(actionSteps);
    root->runAction(action);
    action->release();

    director.getScheduler().update(0.1f);
    director.getActionManager().update(0.1f);
    ZC_CHECK_EQ(scheduleCalls, 1);
    ZC_CHECK_EQ(actionSteps, 1);

    director.pushScene(middle);
    director.pushScene(top);
    ZC_CHECK_EQ(director.getRunningScene(), top);
    ZC_CHECK_EQ(director.getSceneCount(), static_cast<mstd::size_t>(3));
    ZC_CHECK(!root->isRunning());
    ZC_CHECK_EQ(root->exitTransitionStartedCount, 1);
    ZC_CHECK_EQ(middle->enterTransitionFinishedCount, 1);
    ZC_CHECK_EQ(top->enterTransitionFinishedCount, 1);

    director.getScheduler().update(0.1f);
    director.getActionManager().update(0.1f);
    ZC_CHECK_EQ(scheduleCalls, 1);
    ZC_CHECK_EQ(actionSteps, 1);

    director.popToRootScene();
    ZC_CHECK_EQ(director.getRunningScene(), root);
    ZC_CHECK_EQ(director.getSceneCount(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(root->enterTransitionFinishedCount, 2);
    ZC_CHECK_EQ(middle->cleanupCount, 1);
    ZC_CHECK_EQ(top->cleanupCount, 1);

    director.getScheduler().update(0.1f);
    director.getActionManager().update(0.1f);
    ZC_CHECK_EQ(scheduleCalls, 2);
    ZC_CHECK_EQ(actionSteps, 2);

    director.pushScene(top);
    director.popScene();
    ZC_CHECK_EQ(director.getRunningScene(), root);
    ZC_CHECK_EQ(top->cleanupCount, 2);

    director.replaceScene(replacement);
    ZC_CHECK_EQ(director.getRunningScene(), replacement);
    ZC_CHECK_EQ(director.getSceneCount(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(root->cleanupCount, 1);
    ZC_CHECK_EQ(replacement->enterTransitionFinishedCount, 1);
    ZC_CHECK_EQ(director.getScheduler().getScheduledCount(), static_cast<mstd::size_t>(0));
    ZC_CHECK_EQ(director.getActionManager().getRunningActionCount(), static_cast<mstd::size_t>(0));

    director.shutdown();
    ZC_CHECK_EQ(director.getRunningScene(), nullptr);
    ZC_CHECK_EQ(director.getSceneCount(), static_cast<mstd::size_t>(0));
    ZC_CHECK_EQ(root->cleanupCount, 1);
    ZC_CHECK_EQ(replacement->cleanupCount, 1);
    ZC_CHECK_EQ(director.getScheduler().getScheduledCount(), static_cast<mstd::size_t>(0));
    ZC_CHECK_EQ(director.getActionManager().getRunningActionCount(), static_cast<mstd::size_t>(0));

    root->release();
    middle->release();
    top->release();
    replacement->release();
}

ZC_TEST(widget_survives_until_its_removal_callback_returns) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    bool callbackCalled = false;
    bool aliveAfterRemoval = false;
    bool destroyed = false;
    auto* widget = new RemovingWidget(destroyed);
    widget->setAnchorPoint({0.f, 0.f});
    widget->setContentSize({100.f, 100.f});
    widget->addEventListener([&](ui::Widget& sender) {
        callbackCalled = true;
        sender.removeFromParent();
        aliveAfterRemoval = !destroyed;
    });
    scene->addChild(widget);
    widget->release();
    director.runWithScene(scene);

    Touch touch;
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch touchBegan(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(touchBegan);

    EventTouch touchEnded(EventTouch::EventCode::ENDED, &touch);
    director.getEventDispatcher().dispatchEvent(touchEnded);

    ZC_CHECK(callbackCalled);
    ZC_CHECK(aliveAfterRemoval);
    ZC_CHECK(destroyed);

    director.shutdown();
    scene->release();
}

ZC_TEST(widget_touch_prefers_topmost_and_drag_out_cancels_click) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* bottom = new TrackingWidget();
    auto* top = new TrackingWidget();
    bottom->setAnchorPoint({0.f, 0.f});
    bottom->setContentSize({100.f, 100.f});
    top->setAnchorPoint({0.f, 0.f});
    top->setContentSize({100.f, 100.f});

    int bottomClicks = 0;
    int topClicks = 0;
    bottom->addEventListener([&](ui::Widget&) { ++bottomClicks; });
    top->addEventListener([&](ui::Widget&) { ++topClicks; });
    scene->addChild(bottom);
    scene->addChild(top);
    bottom->release();
    top->release();
    director.runWithScene(scene);

    Touch touch;
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch began(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(began);
    ZC_CHECK(top->pressed());
    ZC_CHECK(!bottom->pressed());

    EventTouch ended(EventTouch::EventCode::ENDED, &touch);
    director.getEventDispatcher().dispatchEvent(ended);
    ZC_CHECK_EQ(topClicks, 1);
    ZC_CHECK_EQ(bottomClicks, 0);

    touch = Touch{};
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch dragBegan(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(dragBegan);
    touch.setTouchInfo(0, 150.f, 150.f);
    EventTouch dragMoved(EventTouch::EventCode::MOVED, &touch);
    director.getEventDispatcher().dispatchEvent(dragMoved);
    ZC_CHECK(!top->pressed());
    EventTouch dragEnded(EventTouch::EventCode::ENDED, &touch);
    director.getEventDispatcher().dispatchEvent(dragEnded);
    ZC_CHECK_EQ(topClicks, 1);
    ZC_CHECK_EQ(bottomClicks, 0);

    touch = Touch{};
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch cancelBegan(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(cancelBegan);
    EventTouch cancelled(EventTouch::EventCode::CANCELLED, &touch);
    director.getEventDispatcher().dispatchEvent(cancelled);
    ZC_CHECK(!top->pressed());
    ZC_CHECK_EQ(topClicks, 1);
    ZC_CHECK_EQ(bottomClicks, 0);

    const auto& pressStates = top->pressStates();
    ZC_CHECK_EQ(pressStates.size(), static_cast<mstd::size_t>(6));
    for (mstd::size_t i = 0; i < pressStates.size(); ++i) {
        ZC_CHECK_EQ(pressStates[i], i % 2 == 0);
    }

    bottom->setLocalZOrder(1);
    touch = Touch{};
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch reorderedBegan(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(reorderedBegan);
    EventTouch reorderedEnded(EventTouch::EventCode::ENDED, &touch);
    director.getEventDispatcher().dispatchEvent(reorderedEnded);
    ZC_CHECK_EQ(topClicks, 1);
    ZC_CHECK_EQ(bottomClicks, 1);

    director.shutdown();
    scene->release();
}

ZC_TEST(widget_touch_places_parent_above_negative_z_child) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* parent = new TrackingWidget();
    auto* backChild = new TrackingWidget();
    parent->setAnchorPoint({0.f, 0.f});
    parent->setContentSize({100.f, 100.f});
    backChild->setAnchorPoint({0.f, 0.f});
    backChild->setContentSize({100.f, 100.f});

    int parentClicks = 0;
    int childClicks = 0;
    parent->addEventListener([&](ui::Widget&) { ++parentClicks; });
    backChild->addEventListener([&](ui::Widget&) { ++childClicks; });
    parent->addChild(backChild, -1);
    scene->addChild(parent);
    backChild->release();
    parent->release();
    director.runWithScene(scene);

    Touch touch;
    touch.setTouchInfo(0, 10.f, 10.f);
    EventTouch began(EventTouch::EventCode::BEGAN, &touch);
    director.getEventDispatcher().dispatchEvent(began);
    EventTouch ended(EventTouch::EventCode::ENDED, &touch);
    director.getEventDispatcher().dispatchEvent(ended);

    ZC_CHECK_EQ(parentClicks, 1);
    ZC_CHECK_EQ(childClicks, 0);

    director.shutdown();
    scene->release();
}

ZC_TEST(widget_touch_honors_render_layer_and_global_z_order) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* back = new TrackingWidget();
    auto* front = new TrackingWidget();
    back->setAnchorPoint({0.f, 0.f});
    back->setContentSize({100.f, 100.f});
    front->setAnchorPoint({0.f, 0.f});
    front->setContentSize({100.f, 100.f});

    int backClicks = 0;
    int frontClicks = 0;
    back->addEventListener([&](ui::Widget&) { ++backClicks; });
    front->addEventListener([&](ui::Widget&) { ++frontClicks; });
    scene->addChild(back, 0);
    scene->addChild(front, 10);
    back->release();
    front->release();
    director.runWithScene(scene);

    auto tap = [&]() {
        Touch touch;
        touch.setTouchInfo(0, 20.f, 20.f);
        EventTouch began(EventTouch::EventCode::BEGAN, &touch);
        director.getEventDispatcher().dispatchEvent(began);
        EventTouch ended(EventTouch::EventCode::ENDED, &touch);
        director.getEventDispatcher().dispatchEvent(ended);
    };

    // Higher localZOrder wins when RenderLayer and globalZOrder match.
    tap();
    ZC_CHECK_EQ(backClicks, 0);
    ZC_CHECK_EQ(frontClicks, 1);

    // Higher globalZOrder overrides localZOrder within the same render layer.
    back->setGlobalZOrder(5);
    tap();
    ZC_CHECK_EQ(backClicks, 1);
    ZC_CHECK_EQ(frontClicks, 1);

    // Higher RenderLayer overrides globalZOrder from a lower layer.
    front->setGlobalZOrder(-100);
    front->setRenderLayer(1);
    tap();
    ZC_CHECK_EQ(backClicks, 1);
    ZC_CHECK_EQ(frontClicks, 2);

    director.shutdown();
    scene->release();
}

ZC_TEST(widget_touch_skips_hidden_widget_and_hidden_ancestor) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* bottom = new TrackingWidget();
    auto* topPanel = Node::create();
    auto* topWidget = new TrackingWidget();
    bottom->setAnchorPoint({0.f, 0.f});
    bottom->setContentSize({100.f, 100.f});
    topWidget->setAnchorPoint({0.f, 0.f});
    topWidget->setContentSize({100.f, 100.f});

    int bottomClicks = 0;
    int topClicks = 0;
    bottom->addEventListener([&](ui::Widget&) { ++bottomClicks; });
    topWidget->addEventListener([&](ui::Widget&) { ++topClicks; });
    topPanel->addChild(topWidget);
    scene->addChild(bottom, 0);
    scene->addChild(topPanel, 1);
    bottom->release();
    topWidget->release();
    director.runWithScene(scene);

    auto tap = [&]() {
        Touch touch;
        touch.setTouchInfo(0, 20.f, 20.f);
        EventTouch began(EventTouch::EventCode::BEGAN, &touch);
        director.getEventDispatcher().dispatchEvent(began);
        EventTouch ended(EventTouch::EventCode::ENDED, &touch);
        director.getEventDispatcher().dispatchEvent(ended);
    };

    // Hidden widget must not swallow touches meant for the widget underneath.
    topWidget->setVisible(false);
    tap();
    ZC_CHECK_EQ(topClicks, 0);
    ZC_CHECK_EQ(bottomClicks, 1);

    // Visible widget under a hidden ancestor must also be skipped.
    topWidget->setVisible(true);
    topPanel->setVisible(false);
    tap();
    ZC_CHECK_EQ(topClicks, 0);
    ZC_CHECK_EQ(bottomClicks, 2);

    // Restoring visibility restores top hit-testing.
    topPanel->setVisible(true);
    tap();
    ZC_CHECK_EQ(topClicks, 1);
    ZC_CHECK_EQ(bottomClicks, 2);

    director.shutdown();
    scene->release();
}

ZC_TEST(node_reparent_refreshes_event_dispatcher_scene_graph_priority) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* first = new TrackingWidget();
    auto* second = new TrackingWidget();
    first->setAnchorPoint({0.f, 0.f});
    first->setContentSize({100.f, 100.f});
    second->setAnchorPoint({0.f, 0.f});
    second->setContentSize({100.f, 100.f});

    int firstClicks = 0;
    int secondClicks = 0;
    first->addEventListener([&](ui::Widget&) { ++firstClicks; });
    second->addEventListener([&](ui::Widget&) { ++secondClicks; });
    scene->addChild(first, 0);
    scene->addChild(second, 0);
    first->release();
    second->release();
    director.runWithScene(scene);

    auto tap = [&]() {
        Touch touch;
        touch.setTouchInfo(0, 20.f, 20.f);
        EventTouch began(EventTouch::EventCode::BEGAN, &touch);
        director.getEventDispatcher().dispatchEvent(began);
        EventTouch ended(EventTouch::EventCode::ENDED, &touch);
        director.getEventDispatcher().dispatchEvent(ended);
    };

    tap();
    ZC_CHECK_EQ(firstClicks, 0);
    ZC_CHECK_EQ(secondClicks, 1);

    // Re-attaching first after second updates arrival order and must mark EventDispatcher dirty.
    scene->addChild(first, 0);
    tap();
    ZC_CHECK_EQ(firstClicks, 1);
    ZC_CHECK_EQ(secondClicks, 1);

    director.shutdown();
    scene->release();
}

ZC_TEST(widget_touch_respects_ancestor_clipping_node) {
    Director& director = Director::getInstance();
    director.shutdown();

    auto* scene = new RecordingScene();
    auto* behind = new TrackingWidget();
    behind->setAnchorPoint({0.f, 0.f});
    behind->setContentSize({100.f, 100.f});

    auto* outerClip = ClippingNode::create();
    outerClip->setAnchorPoint({0.f, 0.f});
    outerClip->setPosition(0.f, 0.f);
    outerClip->setContentSize({60.f, 60.f});

    auto* innerClip = ClippingNode::create(Rect{0.f, 0.f, 40.f, 40.f});
    innerClip->setAnchorPoint({0.f, 0.f});
    innerClip->setPosition(0.f, 0.f);

    auto* clippedWidget = new TrackingWidget();
    clippedWidget->setAnchorPoint({0.f, 0.f});
    clippedWidget->setContentSize({100.f, 100.f});

    int behindClicks = 0;
    int clippedClicks = 0;
    behind->addEventListener([&](ui::Widget&) { ++behindClicks; });
    clippedWidget->addEventListener([&](ui::Widget&) { ++clippedClicks; });

    innerClip->addChild(clippedWidget);
    outerClip->addChild(innerClip);
    scene->addChild(behind, 0);
    scene->addChild(outerClip, 1);
    behind->release();
    clippedWidget->release();
    director.runWithScene(scene);

    auto tapAt = [&](float x, float y) {
        Touch touch;
        touch.setTouchInfo(0, x, y);
        EventTouch began(EventTouch::EventCode::BEGAN, &touch);
        director.getEventDispatcher().dispatchEvent(began);
        EventTouch ended(EventTouch::EventCode::ENDED, &touch);
        director.getEventDispatcher().dispatchEvent(ended);
    };

    // Inside both clips -> top clippedWidget receives and swallows the touch.
    tapAt(20.f, 20.f);
    ZC_CHECK_EQ(clippedClicks, 1);
    ZC_CHECK_EQ(behindClicks, 0);

    // Inside outerClip [0..60] but outside innerClip [0..40] -> clippedWidget ignored, behind wins.
    tapAt(50.f, 50.f);
    ZC_CHECK_EQ(clippedClicks, 1);
    ZC_CHECK_EQ(behindClicks, 1);

    // Outside both clips -> behind wins.
    tapAt(80.f, 80.f);
    ZC_CHECK_EQ(clippedClicks, 1);
    ZC_CHECK_EQ(behindClicks, 2);

    // Disabling innerClip lets (50, 50) hit clippedWidget, while outerClip still clips (80, 80).
    innerClip->setClippingEnabled(false);
    tapAt(50.f, 50.f);
    ZC_CHECK_EQ(clippedClicks, 2);
    ZC_CHECK_EQ(behindClicks, 2);

    tapAt(80.f, 80.f);
    ZC_CHECK_EQ(clippedClicks, 2);
    ZC_CHECK_EQ(behindClicks, 3);

    // Disabling outerClip lets (80, 80) hit clippedWidget too.
    outerClip->setClippingEnabled(false);
    tapAt(80.f, 80.f);
    ZC_CHECK_EQ(clippedClicks, 3);
    ZC_CHECK_EQ(behindClicks, 3);

    director.shutdown();
    scene->release();
}

ZC_TEST(director_maps_left_mouse_drag_to_touch_sequence) {
    Director& director = Director::getInstance();
    director.shutdown();
    AutoreleasePool pool("mouse touch mapping test");
    mstd::vector<EventTouch::EventCode> eventCodes;
    Vec2 moveDelta{};

    auto* listener = EventListenerTouchOneByOne::create();
    listener->onTouchBegan = [&](Touch& touch, EventTouch& event) {
        eventCodes.push_back(event.getEventCode());
        ZC_CHECK_NEAR(touch.getLocation().x, 10.f, 1e-4);
        ZC_CHECK_NEAR(touch.getStartLocation().y, 20.f, 1e-4);
        return true;
    };
    listener->onTouchMoved = [&](Touch& touch, EventTouch& event) {
        eventCodes.push_back(event.getEventCode());
        moveDelta = touch.getDelta();
    };
    listener->onTouchEnded = [&](Touch& touch, EventTouch& event) {
        eventCodes.push_back(event.getEventCode());
        ZC_CHECK_NEAR(touch.getLocation().x, 18.f, 1e-4);
        ZC_CHECK_NEAR(touch.getLocation().y, 29.f, 1e-4);
    };
    director.getEventDispatcher().addEventListenerWithFixedPriority(listener, -1);

    ViewDelegate& viewDelegate = director;
    viewDelegate.onViewMouseButtonEvent(
        static_cast<int>(EventMouse::MouseButton::BUTTON_RIGHT), 0, true, 1.f, 2.f);
    viewDelegate.onViewMouseButtonEvent(
        static_cast<int>(EventMouse::MouseButton::BUTTON_RIGHT), 0, false, 1.f, 2.f);
    ZC_CHECK(eventCodes.empty());

    viewDelegate.onViewMouseButtonEvent(
        static_cast<int>(EventMouse::MouseButton::BUTTON_LEFT), 0, true, 10.f, 20.f);
    viewDelegate.onViewMouseMoveEvent(15.f, 25.f, 5.f, 5.f);
    viewDelegate.onViewMouseButtonEvent(
        static_cast<int>(EventMouse::MouseButton::BUTTON_LEFT), 0, false, 18.f, 29.f);

    ZC_CHECK_EQ(eventCodes.size(), static_cast<mstd::size_t>(3));
    ZC_CHECK_EQ(eventCodes[0], EventTouch::EventCode::BEGAN);
    ZC_CHECK_EQ(eventCodes[1], EventTouch::EventCode::MOVED);
    ZC_CHECK_EQ(eventCodes[2], EventTouch::EventCode::ENDED);
    ZC_CHECK_NEAR(moveDelta.x, 5.f, 1e-4);
    ZC_CHECK_NEAR(moveDelta.y, 5.f, 1e-4);

    director.getEventDispatcher().removeAllEventListeners();
}

ZC_TEST(director_applies_frame_callback_scene_changes_at_a_safe_point) {
    Director& director = Director::getInstance();
    director.shutdown();
    ZC_CHECK(director.init(320, 180, "headless"));

    auto* root = new RecordingScene();
    auto* next = new RecordingScene();
    bool callbackRan = false;
    bool rootWasStillRunningInsideCallback = false;
    director.runWithScene(root);
    root->scheduleOnce("push_scene", [&](float) {
        director.pushScene(next);
        callbackRan = true;
        rootWasStillRunningInsideCallback = director.getRunningScene() == root;
    });

    ZC_CHECK(director.mainLoop());
    ZC_CHECK(callbackRan);
    ZC_CHECK(rootWasStillRunningInsideCallback);
    ZC_CHECK_EQ(director.getRunningScene(), next);
    ZC_CHECK_EQ(director.getSceneCount(), static_cast<mstd::size_t>(2));
    ZC_CHECK_EQ(root->exitTransitionStartedCount, 1);
    ZC_CHECK_EQ(next->enterTransitionFinishedCount, 1);

    director.shutdown();
    root->release();
    next->release();
}

ZC_TEST(director_finishes_incoming_lifecycle_after_fade_transition) {
    Director& director = Director::getInstance();
    director.shutdown();
    ZC_CHECK(director.init(320, 180, "headless"));

    auto* outgoing = new RecordingScene();
    auto* incoming = new RecordingScene();
    auto* incomingChild = new RecordingScene();
    incoming->addChild(incomingChild);
    director.runWithScene(outgoing);
    director.replaceScene(incoming, 0.18f);

    ZC_CHECK(director.mainLoop());
    ZC_CHECK_EQ(director.getRunningScene(), outgoing);
    ZC_CHECK(director.isSceneTransitioning());

    ZC_CHECK(director.mainLoop());
    ZC_CHECK_EQ(director.getRunningScene(), incoming);
    ZC_CHECK_EQ(outgoing->exitTransitionStartedCount, 1);
    ZC_CHECK_EQ(incoming->enterCount, 1);
    ZC_CHECK_EQ(incoming->enterTransitionFinishedCount, 0);
    ZC_CHECK_EQ(incomingChild->enterCount, 1);
    ZC_CHECK_EQ(incomingChild->enterTransitionFinishedCount, 0);

    ZC_CHECK(director.mainLoop());
    ZC_CHECK(director.mainLoop());
    ZC_CHECK(!director.isSceneTransitioning());
    ZC_CHECK_EQ(incoming->enterTransitionFinishedCount, 1);
    ZC_CHECK_EQ(incomingChild->enterTransitionFinishedCount, 1);

    director.shutdown();
    outgoing->release();
    incoming->release();
    incomingChild->release();
}

ZC_TEST(node_schedule_update_is_opt_in_during_main_loop) {
    class UpdateCounterNode final : public Node {
    public:
        explicit UpdateCounterNode(mstd::vector<int>& log, int id) : _log(log), _id(id) {}
        void update(float) override { _log.push_back(_id); }

    private:
        mstd::vector<int>& _log;
        int _id{};
    };

    Director& director = Director::getInstance();
    director.shutdown();
    ZC_CHECK(director.init(320, 180, "headless"));

    mstd::vector<int> log;
    auto* scene = new RecordingScene();
    auto* idleNode = new UpdateCounterNode(log, 0);
    auto* highPriority = new UpdateCounterNode(log, 1);
    auto* lowPriority = new UpdateCounterNode(log, 2);
    scene->addChild(idleNode);
    scene->addChild(lowPriority);
    scene->addChild(highPriority);
    lowPriority->scheduleUpdate(10);
    highPriority->scheduleUpdate(-5);
    director.runWithScene(scene);

    ZC_CHECK(director.mainLoop());
    ZC_CHECK_EQ(log.size(), static_cast<mstd::size_t>(2));
    ZC_CHECK_EQ(log[0], 1);
    ZC_CHECK_EQ(log[1], 2);

    log.clear();
    highPriority->unscheduleUpdate();
    ZC_CHECK(director.mainLoop());
    ZC_CHECK_EQ(log.size(), static_cast<mstd::size_t>(1));
    ZC_CHECK_EQ(log[0], 2);

    director.shutdown();
    scene->release();
    idleNode->release();
    highPriority->release();
    lowPriority->release();
}
