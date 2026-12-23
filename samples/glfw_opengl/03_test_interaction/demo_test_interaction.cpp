/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   March 2026
 *
 * Autodoc:   yes
 *
 * ----------------------------------------------------------------------
 */

#ifdef VNE_TESTBED_INTERACTION

#include "demo_test_interaction.h"

#include "vertexnova/interaction/free_look_manipulator.h"
#include "vertexnova/interaction/trackball_manipulator.h"
#include "vertexnova/interaction/ortho_2d_manipulator.h"

#include "vertexnova/testbed/app/application.h"
#include "vertexnova/testbed/app/demo_factory.h"

#include "vertexnova/events/event.h"
#include "vertexnova/events/mouse_event.h"
#include "vertexnova/events/types.h"
#include "vertexnova/events/window_event.h"

#include <vertexnova/math/core/constants.h>

#ifdef VNE_TESTBED_IMGUI
#include "vertexnova/testbed/imgui/imgui_layer.h"
#include <imgui.h>
#endif

#ifdef VNE_TESTBED_VNEIO
#include "vertexnova/testbed/utils/mesh_layer.h"
#endif

#include <algorithm>

#include "../common/base_scene_layer.h"
#include "../common/path_utils.h"

#include <filesystem>
#include <iterator>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace vne::samples {

namespace {

constexpr double kFixedDt = 0.016;
constexpr int kRenderSortKey = 999;
constexpr float kDefaultViewportW = 1280.0f;
constexpr float kDefaultViewportH = 720.0f;

const vne::math::Vec3f kDefaultCameraPosition{4.0f, 3.0f, 6.0f};
const vne::math::Vec3f kDefaultTargetPosition{0.0f, 0.0f, 0.0f};
const vne::math::Vec3f kDefaultCameraUp{0.0f, 1.0f, 0.0f};

ControllerVariant makeController(ControllerKind kind, vne::interaction::FreeLookMode nav_mode) {
    switch (kind) {
        case ControllerKind::eInspect3D:
            return vne::interaction::Inspect3DController{};
        case ControllerKind::eNavigation: {
            vne::interaction::Navigation3DController c;
            c.setMode(nav_mode);
            return c;
        }
        case ControllerKind::eOrtho2D:
            return vne::interaction::Ortho2DController{};
    }
    return vne::interaction::Inspect3DController{};
}

[[nodiscard]] bool isMouseEvent(vne::events::EventType type) noexcept {
    using ET = vne::events::EventType;
    return type == ET::eMouseMoved || type == ET::eMouseScrolled || type == ET::eMouseButtonPressed
           || type == ET::eMouseButtonReleased || type == ET::eMouseButtonDoubleClicked;
}

/** Passes a copy of the mouse event, placed at (x, y), to @p send. */
template<typename Send>
void sendAt(const vne::events::Event& event, double x, double y, Send&& send) {
    using ET = vne::events::EventType;
    switch (event.type()) {
        case ET::eMouseMoved: {
            const auto& e = static_cast<const vne::events::MouseMovedEvent&>(event);
            send(vne::events::MouseMovedEvent(x, y, e.modifiers(), e.windowId()));
            break;
        }
        case ET::eMouseScrolled: {
            const auto& e = static_cast<const vne::events::MouseScrolledEvent&>(event);
            send(vne::events::MouseScrolledEvent(e.xOffset(), e.yOffset(), x, y, e.modifiers(), e.windowId()));
            break;
        }
        case ET::eMouseButtonPressed: {
            const auto& e = static_cast<const vne::events::MouseButtonPressedEvent&>(event);
            send(vne::events::MouseButtonPressedEvent(e.button(), e.modifiers(), x, y, e.windowId()));
            break;
        }
        case ET::eMouseButtonReleased: {
            const auto& e = static_cast<const vne::events::MouseButtonReleasedEvent&>(event);
            send(vne::events::MouseButtonReleasedEvent(e.button(), e.modifiers(), x, y, e.windowId()));
            break;
        }
        case ET::eMouseButtonDoubleClicked: {
            const auto& e = static_cast<const vne::events::MouseButtonDoubleClickedEvent&>(event);
            send(vne::events::MouseButtonDoubleClickedEvent(e.button(), e.modifiers(), x, y, e.windowId()));
            break;
        }
        default:
            break;
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// InteractionTestLayer implementation
// ---------------------------------------------------------------------------

InteractionTestLayer::InteractionTestLayer()
    : vne::testbed::ILayer("InteractionTestLayer") {
    for (size_t i = 0; i < static_cast<size_t>(kMaxViewports); ++i) {
        controllers_[i] = makeController(ControllerKind::eInspect3D, navigation_mode_);
    }
}

void InteractionTestLayer::setCamera(std::shared_ptr<vne::scene::ICamera> camera) {
    camera_ = std::move(camera);
    dispatchSetCamera(camera_);
}

void InteractionTestLayer::setSceneLayer(BaseSceneLayer* scene) {
    scene_layer_ = scene;
    setCamerasFromScene();
}

void InteractionTestLayer::setCamerasFromScene() {
    if (!scene_layer_) {
        return;
    }
    const auto cams = scene_layer_->getActiveCameras();
    camera_ = cams.empty() ? nullptr : cams[0];
    for (size_t i = 0; i < static_cast<size_t>(kMaxViewports); ++i) {
        auto viewport_camera = (i < cams.size()) ? cams[i] : (cams.empty() ? nullptr : cams[0]);
        std::visit(
            [&viewport_camera](auto& c) {
                if (viewport_camera) {
                    c.setCamera(viewport_camera);
                }
            },
            controllers_[i]);
    }
}

bool InteractionTestLayer::isManipulatorCompatibleWithCamera(bool use_perspective) const {
    if (current_kind_ == ControllerKind::eOrtho2D) {
        return !use_perspective;
    }
    return true;
}

#ifdef VNE_TESTBED_IMGUI
void InteractionTestLayer::setImGuiLayer(vne::testbed::ImGuiLayer* layer) {
    imgui_layer_ = layer;
}

void InteractionTestLayer::setMeshLayer(vne::testbed::MeshLayer* layer) noexcept {
    mesh_layer_ = layer;
}
#endif

void InteractionTestLayer::dispatchViewportSize(float w, float h) {
    for (auto& v : controllers_) {
        std::visit([w, h](auto& c) { c.onResize(w, h); }, v);
    }
}

void InteractionTestLayer::dispatchEvent(const vne::events::Event& event, int viewport_index, double event_dt) {
    if (viewport_index < 0 || viewport_index >= kMaxViewports) {
        viewport_index = 0;
    }
    std::visit([&event, event_dt](auto& c) { c.onEvent(event, event_dt); },
               controllers_[static_cast<size_t>(viewport_index)]);
}

int InteractionTestLayer::hoveredViewport() const {
#ifdef VNE_TESTBED_IMGUI
    if (imgui_layer_) {
        return imgui_layer_->getHoveredViewportIndex(static_cast<float>(last_x_), static_cast<float>(last_y_));
    }
#endif
    return 0;
}

void InteractionTestLayer::endDrag() noexcept {
    drag_buttons_.clear();
    drag_viewport_ = -1;
}

void InteractionTestLayer::routeMouseEvent(const vne::events::Event& event) {
    using ET = vne::events::EventType;
    // The GLFW window reports positions only with move events; other events happen at the last known position.
    if (event.type() == ET::eMouseMoved) {
        const auto& e = static_cast<const vne::events::MouseMovedEvent&>(event);
        last_x_ = e.x();
        last_y_ = e.y();
    }

    // A drag belongs to the viewport where it started, wherever the cursor goes.
    const int viewport_index = (drag_viewport_ >= 0) ? drag_viewport_ : hoveredViewport();
    if (event.type() == ET::eMouseButtonReleased) {
        const auto& e = static_cast<const vne::events::MouseButtonReleasedEvent&>(event);
        if (drag_buttons_.erase(e.button()) == 0) {
            return;  // The press did not go to a viewport.
        }
        if (drag_buttons_.empty()) {
            drag_viewport_ = -1;
        }
    }
    if (viewport_index < 0) {
        return;
    }
    if (event.type() == ET::eMouseButtonPressed) {
        drag_buttons_.insert(static_cast<const vne::events::MouseButtonPressedEvent&>(event).button());
        drag_viewport_ = viewport_index;
    }

    double local_x = last_x_;
    double local_y = last_y_;
#ifdef VNE_TESTBED_IMGUI
    if (imgui_layer_) {
        float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
        if (imgui_layer_->getViewportRect(viewport_index, min_x, min_y, max_x, max_y)) {
            auto x = static_cast<float>(last_x_);
            auto y = static_cast<float>(last_y_);
            imgui_layer_->clientMouseToImGuiScreen(x, y);
            local_x = static_cast<double>(x - min_x);
            local_y = static_cast<double>(y - min_y);
            std::visit([w = max_x - min_x, h = max_y - min_y](auto& c) { c.onResize(w, h); },
                       controllers_[static_cast<size_t>(viewport_index)]);
        }
    }
#endif
    // Drag inertia is sampled from the real frame time.
    sendAt(event, local_x, local_y, [this, viewport_index](const vne::events::Event& local_event) {
        dispatchEvent(local_event, viewport_index, last_frame_dt_);
    });
}

void InteractionTestLayer::dispatchUpdate(double dt) {
    for (auto& v : controllers_) {
        std::visit([dt](auto& c) { c.onUpdate(dt); }, v);
    }
}

void InteractionTestLayer::dispatchSetCamera(std::shared_ptr<vne::scene::ICamera> camera) {
    if (!camera) {
        return;
    }
    for (auto& v : controllers_) {
        std::visit([&camera](auto& c) { c.setCamera(camera); }, v);
    }
}

void InteractionTestLayer::dispatchReset() {
    for (auto& v : controllers_) {
        std::visit([](auto& c) { c.reset(); }, v);
    }
}

void InteractionTestLayer::onAttach(vne::testbed::AppContext& app_context) {
    const auto vpw = app_context.window ? static_cast<float>(app_context.window->getWidth()) : kDefaultViewportW;
    const auto vph = app_context.window ? static_cast<float>(app_context.window->getHeight()) : kDefaultViewportH;
    dispatchViewportSize(vpw, vph);
}

void InteractionTestLayer::onDetach() {}

void InteractionTestLayer::onUpdate(float dt) {
    last_frame_dt_ = static_cast<double>(dt > 0.0f ? dt : 1.0f / 60.0f);
#ifdef VNE_TESTBED_IMGUI
    if (imgui_layer_) {
        for (int i = 0; i < kMaxViewports; ++i) {
            float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
            if (imgui_layer_->getViewportRect(i, min_x, min_y, max_x, max_y)) {
                const float vp_w = max_x - min_x;
                const float vp_h = max_y - min_y;
                auto& v = controllers_[static_cast<size_t>(i)];
                std::visit([vp_w, vp_h](auto& c) { c.onResize(vp_w, vp_h); }, v);
            }
        }
    }
#endif
    dispatchUpdate(static_cast<double>(dt));
}

void InteractionTestLayer::onEvent(const vne::events::Event& event) {
    using ET = vne::events::EventType;
    if (event.type() == ET::eWindowResize) {
        const auto& e = static_cast<const vne::events::WindowResizeEvent&>(event);
        dispatchViewportSize(static_cast<float>(e.width()), static_cast<float>(e.height()));
        return;
    }
    if (isMouseEvent(event.type())) {
        routeMouseEvent(event);
        return;
    }
    if (event.type() == ET::eKeyReleased) {
        // The cursor may have moved to another viewport since the press, so every controller gets the release.
        for (int i = 0; i < kMaxViewports; ++i) {
            dispatchEvent(event, i, kFixedDt);
        }
        return;
    }
    dispatchEvent(event, (drag_viewport_ >= 0) ? drag_viewport_ : hoveredViewport(), kFixedDt);
}

void InteractionTestLayer::setControllerKind(ControllerKind kind) {
    current_kind_ = kind;
    endDrag();

    // Apply pose-reset before tearing down old controllers so resetCamera still has a camera to reset.
    if (switch_policy_.reset_pose_to_default) {
        resetCamera();
    }

    // Step 1: clear accumulated scene scale so new manipulators syncFromCamera with scale=1.
    if (camera_ && switch_policy_.reset_scene_scale) {
        camera_->setSceneScale(1.0f);
        camera_->updateMatrices();
    }

    const auto vpw = kDefaultViewportW;
    const auto vph = kDefaultViewportH;
    for (size_t i = 0; i < static_cast<size_t>(kMaxViewports); ++i) {
        controllers_[i] = makeController(kind, navigation_mode_);
        std::visit([vpw, vph](auto& c) { c.onResize(vpw, vph); }, controllers_[i]);
    }

    // Step 2: reset rig + mapper state on fresh controllers before attaching camera.
    if (switch_policy_.reset_rig_state) {
        dispatchReset();
    }

    // Step 3: attach camera — triggers syncFromCamera() in each manipulator from a clean scale baseline.
    dispatchSetCamera(camera_);

    // New controllers start with the library default; keep what the user picked in the panel.
    setZoomMethod(zoom_method_);
}

void InteractionTestLayer::setZoomMethod(vne::interaction::ZoomMethod method) {
    zoom_method_ = method;
    for (auto& v : controllers_) {
        std::visit(
            [method](auto& c) {
                if constexpr (std::is_same_v<std::decay_t<decltype(c)>, vne::interaction::Inspect3DController>) {
                    c.trackballManipulator().setZoomMethod(method);
                } else if constexpr (std::is_same_v<std::decay_t<decltype(c)>,
                                                    vne::interaction::Navigation3DController>) {
                    c.freeLookManipulator().setZoomMethod(method);
                } else if constexpr (std::is_same_v<std::decay_t<decltype(c)>, vne::interaction::Ortho2DController>) {
                    c.ortho2DManipulator().setZoomMethod(method);
                }
            },
            v);
    }
}

void InteractionTestLayer::setViewDirection(vne::interaction::ViewDirection dir) {
    for (auto& v : controllers_) {
        std::visit(
            [dir](auto& c) {
                if constexpr (std::is_same_v<std::decay_t<decltype(c)>, vne::interaction::Inspect3DController>) {
                    c.trackballManipulator().setViewDirection(dir);
                }
            },
            v);
    }
}

void InteractionTestLayer::resetCamera() {
    if (!camera_) {
        return;
    }
    camera_->setPosition(kDefaultCameraPosition);
    camera_->setTarget(kDefaultTargetPosition);
    camera_->setUp(kDefaultCameraUp);
    camera_->setSceneScale(1.0f);  // clear any accumulated SceneScale zoom
    camera_->updateMatrices();
    dispatchReset();
}

void InteractionTestLayer::setMoveSpeed(float speed) {
    auto* nav = getNavController(0);
    if (nav) {
        nav->setMoveSpeed(speed);
    }
}

void InteractionTestLayer::setMouseSensitivity(float sensitivity) {
    auto* nav = getNavController(0);
    if (nav) {
        nav->setMouseSensitivity(sensitivity);
    }
}

void InteractionTestLayer::setSprintMultiplier(float mult) {
    auto* nav = getNavController(0);
    if (nav) {
        nav->setSprintMultiplier(mult);
    }
}

void InteractionTestLayer::setSlowMultiplier(float mult) {
    auto* nav = getNavController(0);
    if (nav) {
        nav->setSlowMultiplier(mult);
    }
}

void InteractionTestLayer::setRotationPivotMode(vne::interaction::OrbitPivotMode mode) {
    for (auto& v : controllers_) {
        std::visit(
            [mode](auto& c) {
                if constexpr (std::is_same_v<std::decay_t<decltype(c)>, vne::interaction::Inspect3DController>) {
                    c.trackballManipulator().setPivotMode(mode);
                }
            },
            v);
    }
}

void InteractionTestLayer::setRotationEnabled(bool enabled) {
    auto* insp = getInspectController(0);
    if (insp) {
        insp->setRotationEnabled(enabled);
    }
    auto* ortho = getOrtho2DController(0);
    if (ortho) {
        ortho->setRotationEnabled(enabled);
    }
}

void InteractionTestLayer::setPanEnabled(bool enabled) {
    auto* insp = getInspectController(0);
    if (insp) {
        insp->setPanEnabled(enabled);
    }
    auto* ortho = getOrtho2DController(0);
    if (ortho) {
        ortho->setPanEnabled(enabled);
    }
}

void InteractionTestLayer::setZoomEnabled(bool enabled) {
    auto* insp = getInspectController(0);
    if (insp) {
        insp->setZoomEnabled(enabled);
    }
    auto* ortho = getOrtho2DController(0);
    if (ortho) {
        ortho->setZoomEnabled(enabled);
    }
}

void InteractionTestLayer::setNavigationMode(vne::interaction::FreeLookMode mode) {
    navigation_mode_ = mode;
    for (auto& v : controllers_) {
        if (auto* nav = std::get_if<vne::interaction::Navigation3DController>(&v)) {
            nav->setMode(mode);
        }
    }
}

vne::math::Vec3f InteractionTestLayer::cameraPosition() const {
    return camera_ ? camera_->getPosition() : vne::math::Vec3f{};
}

vne::math::Vec3f InteractionTestLayer::cameraTarget() const {
    return camera_ ? camera_->getTarget() : vne::math::Vec3f{};
}

vne::interaction::Inspect3DController* InteractionTestLayer::getInspectController(int index) noexcept {
    if (index < 0 || index >= kMaxViewports || current_kind_ != ControllerKind::eInspect3D) {
        return nullptr;
    }
    return std::get_if<vne::interaction::Inspect3DController>(&controllers_[static_cast<size_t>(index)]);
}

vne::interaction::Navigation3DController* InteractionTestLayer::getNavController(int index) noexcept {
    if (index < 0 || index >= kMaxViewports || current_kind_ != ControllerKind::eNavigation) {
        return nullptr;
    }
    return std::get_if<vne::interaction::Navigation3DController>(&controllers_[static_cast<size_t>(index)]);
}

vne::interaction::Ortho2DController* InteractionTestLayer::getOrtho2DController(int index) noexcept {
    if (index < 0 || index >= kMaxViewports || current_kind_ != ControllerKind::eOrtho2D) {
        return nullptr;
    }
    return std::get_if<vne::interaction::Ortho2DController>(&controllers_[static_cast<size_t>(index)]);
}

// ---------------------------------------------------------------------------
// InteractionSettingsLayer implementation
// ---------------------------------------------------------------------------
#ifdef VNE_TESTBED_IMGUI

InteractionSettingsLayer::InteractionSettingsLayer()
    : vne::testbed::ILayer("InteractionSettingsLayer") {
    setRenderSortKey(kRenderSortKey);
}

void InteractionSettingsLayer::setImGuiLayer(vne::testbed::ImGuiLayer* layer) {
    imgui_layer_ = layer;
}

void InteractionSettingsLayer::setInteractionLayer(InteractionTestLayer* layer) {
    interaction_layer_ = layer;
}

void InteractionSettingsLayer::setMeshLayer(vne::testbed::MeshLayer* layer) {
    mesh_layer_ = layer;
}

void InteractionSettingsLayer::setMeshesDir(std::string dir) {
    meshes_dir_ = std::move(dir);
    mesh_files_.clear();
    selected_mesh_idx_ = -1;
    if (meshes_dir_.empty()) {
        return;
    }
    std::error_code ec;
    if (!std::filesystem::exists(meshes_dir_, ec) || ec) {
        return;
    }
    static const std::vector<std::string> kExts = {".ply", ".obj", ".stl", ".fbx", ".gltf", ".glb"};
    for (const auto& entry : std::filesystem::directory_iterator(meshes_dir_, ec)) {
        if (ec) {
            break;
        }
        if (!entry.is_regular_file()) {
            continue;
        }
        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
        for (const auto& e : kExts) {
            if (ext == e) {
                mesh_files_.push_back(entry.path());
                break;
            }
        }
    }
    std::sort(mesh_files_.begin(), mesh_files_.end());

    if (mesh_layer_ && !mesh_layer_->getMeshPath().empty()) {
        std::filesystem::path cur(mesh_layer_->getMeshPath());
        for (int i = 0; i < static_cast<int>(mesh_files_.size()); ++i) {
            if (mesh_files_[static_cast<size_t>(i)] == cur) {
                selected_mesh_idx_ = i;
                break;
            }
        }
    }
}

void InteractionSettingsLayer::onAttach(vne::testbed::AppContext& /*app_context*/) {
    if (imgui_layer_) {
        imgui_layer_->setSettingsCallback([this]() { renderPanel(); });
        imgui_layer_->setViewportOverlayCallback([this](int idx) { handleViewportDrop(idx); });
    }
}

void InteractionSettingsLayer::onDetach() {
    if (imgui_layer_) {
        imgui_layer_->setSettingsCallback(nullptr);
        imgui_layer_->setViewportOverlayCallback(nullptr);
        imgui_layer_ = nullptr;
    }
    interaction_layer_ = nullptr;
    mesh_layer_ = nullptr;
    last_manip_synced_controller_kind_.reset();
}

void InteractionSettingsLayer::loadMesh(const std::filesystem::path& path) {
#ifdef VNE_TESTBED_VNEIO
    if (mesh_layer_) {
        mesh_layer_->reloadMesh(path.string());
    }
#else
    (void)path;
#endif
}

void InteractionSettingsLayer::handleViewportDrop(int /*viewport_index*/) {
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("VNE_MESH_PATH")) {
            const char* path_str = static_cast<const char*>(payload->Data);
            std::filesystem::path dropped(path_str);
            loadMesh(dropped);
            for (int i = 0; i < static_cast<int>(mesh_files_.size()); ++i) {
                if (mesh_files_[static_cast<size_t>(i)] == dropped) {
                    selected_mesh_idx_ = i;
                    break;
                }
            }
        }
        ImGui::EndDragDropTarget();
    }
}

void InteractionSettingsLayer::setSceneLayer(BaseSceneLayer* layer) {
    scene_layer_ = layer;
}

void InteractionSettingsLayer::renderPanel() {
    if (!interaction_layer_) {
        return;
    }
    auto& il = *interaction_layer_;
    auto& ui = uiSettings();

    if (scene_layer_ && ImGui::CollapsingHeader("Scene", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Show grid", &scene_layer_->uiSettings().show_grid);
        ImGui::Checkbox("Show axes", &scene_layer_->uiSettings().show_axes);
    }

    renderCameraSettings();
    renderManipulatorSettings();

    const ControllerKind cur = il.getControllerKind();
    const bool is_persp = !scene_layer_ || scene_layer_->uiSettings().use_perspective;
    const bool show_zoom =
        (cur == ControllerKind::eInspect3D || cur == ControllerKind::eNavigation || cur == ControllerKind::eOrtho2D);
    if (show_zoom) {
        if (ImGui::CollapsingHeader("Zoom Method", ImGuiTreeNodeFlags_DefaultOpen)) {
            using ZM = vne::interaction::ZoomMethod;
            const char* znames[] = {"SceneScale", "ChangeFov", "DollyToCoi"};
            const ZM zvals[] = {ZM::eSceneScale, ZM::eChangeFov, ZM::eDollyToCoi};
            if (ImGui::Combo("Method##zoom", &ui.zoom_idx, znames, 3)) {
                il.setZoomMethod(zvals[ui.zoom_idx]);
            }
            ImGui::Spacing();
            if (ui.zoom_idx == 0) {
                ImGui::TextDisabled("SceneScale: XY scale in view matrix — no clip change, works on both projections.");
            } else if (ui.zoom_idx == 1) {
                if (is_persp) {
                    ImGui::TextDisabled("ChangeFov (persp): adjusts field-of-view angle.");
                } else {
                    ImGui::TextDisabled("ChangeFov (ortho): adjusts orthographic half-extents (same effect as dolly).");
                }
            } else {
                if (is_persp) {
                    ImGui::TextDisabled("DollyToCoi (persp): moves eye along view ray toward pivot.");
                } else {
                    ImGui::TextDisabled("DollyToCoi (ortho): adjusts ortho bounds anchored at cursor position.");
                }
            }
        }
    }

    // On-switch policy
    if (ImGui::CollapsingHeader("On Switch Policy")) {
        ImGui::Checkbox("Reset scene scale on switch##policy", &ui.on_switch_reset_scene_scale);
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Clears accumulated SceneScale zoom when changing controller or projection.\nPrevents "
                              "zoom artifacts carrying over.");
        }
        ImGui::Checkbox("Reset rig state on switch##policy", &ui.on_switch_reset_rig_state);
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "Clears in-flight gestures (drag, inertia) when switching.\nPrevents orphaned pan/rotate velocity.");
        }
        ImGui::Checkbox("Reset pose to defaults on switch##policy", &ui.on_switch_reset_pose);
        ImGui::SameLine();
        ImGui::TextDisabled("(?)");
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Snaps camera back to default position/target when switching.\nUseful for clean "
                              "comparisons between controllers.");
        }
    }

    if (cur == ControllerKind::eInspect3D) {
        if (ImGui::CollapsingHeader("View Direction", ImGuiTreeNodeFlags_DefaultOpen)) {
            using VD = vne::interaction::ViewDirection;
            struct {
                const char* label;
                VD dir;
            } presets[] = {
                {"Front", VD::eFront},
                {"Back", VD::eBack},
                {"Left", VD::eLeft},
                {"Right", VD::eRight},
                {"Top", VD::eTop},
                {"Bottom", VD::eBottom},
                {"Iso", VD::eIso},
            };
            for (auto& p : presets) {
                if (ImGui::Button(p.label)) {
                    il.setViewDirection(p.dir);
                }
                ImGui::SameLine();
            }
            ImGui::NewLine();
        }
    }

    if (ImGui::CollapsingHeader("Camera State", ImGuiTreeNodeFlags_DefaultOpen)) {
        auto* cam_ptr = scene_layer_ ? scene_layer_->getActiveCameraPtr(0) : nullptr;
        if (cam_ptr) {
            const auto pos = cam_ptr->getPosition();
            const auto tgt = cam_ptr->getTarget();
            const auto quat = cam_ptr->getOrientation();
            const float scene_scale = cam_ptr->getSceneScale();
            const float look_dist = (pos - tgt).length();

            ImGui::Text("Position:   %.3f  %.3f  %.3f",
                        static_cast<double>(pos.x()),
                        static_cast<double>(pos.y()),
                        static_cast<double>(pos.z()));
            ImGui::Text("Target:     %.3f  %.3f  %.3f  [derived, read-only]",
                        static_cast<double>(tgt.x()),
                        static_cast<double>(tgt.y()),
                        static_cast<double>(tgt.z()));
            ImGui::Text("Look dist:  %.3f", static_cast<double>(look_dist));
            ImGui::Text("Quat(xyzw): %.3f  %.3f  %.3f  %.3f",
                        static_cast<double>(quat.x),
                        static_cast<double>(quat.y),
                        static_cast<double>(quat.z),
                        static_cast<double>(quat.w));
            if (scene_scale != 1.0f) {
                ImGui::TextColored(ImVec4(1.f, 0.45f, 0.15f, 1.f),
                                   "Scene scale: %.4f  (non-unity)",
                                   static_cast<double>(scene_scale));
            } else {
                ImGui::TextDisabled("Scene scale: 1.0 (identity)");
            }
            ImGui::Separator();

            // Edit mode
            const char* edit_modes[] = {"Look-at (pos + target + up)", "Pose (pos + euler)"};
            ImGui::Combo("Edit mode##camedit", &ui.cam_edit_mode, edit_modes, 2);
            ImGui::Spacing();

            if (ui.cam_edit_mode == 0) {
                ImGui::InputFloat3("Position##lookat", &ui.edit_pos.x());
                ImGui::InputFloat3("Target##lookat", &ui.edit_target.x());
                ImGui::InputFloat3("Up##lookat", &ui.edit_up.x());
                if (ImGui::Button("Apply lookAt")) {
                    if (scene_layer_) {
                        for (const auto& cam : scene_layer_->getActiveCameras()) {
                            if (cam) {
                                cam->lookAt(ui.edit_pos, ui.edit_target, ui.edit_up);
                                cam->updateMatrices();
                            }
                        }
                        scene_layer_->syncCameraPositionTargetUp();
                        scene_layer_->invalidateOrthoProjectionSync();
                        il.setCamerasFromScene();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Snap from camera##lookat")) {
                    ui.edit_pos = pos;
                    ui.edit_target = tgt;
                    ui.edit_up = cam_ptr->getUp();
                }
            } else {
                ImGui::InputFloat3("Position##pose", &ui.edit_pos.x());
                ImGui::SliderFloat("Yaw##pose", &ui.edit_yaw_deg, -180.f, 180.f, "%.1f deg");
                ImGui::SliderFloat("Pitch##pose", &ui.edit_pitch_deg, -89.f, 89.f, "%.1f deg");
                ImGui::SliderFloat("Roll##pose", &ui.edit_roll_deg, -180.f, 180.f, "%.1f deg");
                if (ImGui::Button("Apply Pose")) {
                    if (scene_layer_) {
                        const float y = vne::math::degToRad(ui.edit_yaw_deg);
                        const float p = vne::math::degToRad(ui.edit_pitch_deg);
                        const float r = vne::math::degToRad(ui.edit_roll_deg);
                        const vne::math::Quatf qy = vne::math::Quatf::fromAxisAngle(vne::math::Vec3f(0.f, 1.f, 0.f), y);
                        const vne::math::Quatf qp = vne::math::Quatf::fromAxisAngle(vne::math::Vec3f(1.f, 0.f, 0.f), p);
                        const vne::math::Quatf qr = vne::math::Quatf::fromAxisAngle(vne::math::Vec3f(0.f, 0.f, 1.f), r);
                        const vne::math::Quatf final_q = (qy * qp * qr).normalized();
                        for (const auto& cam : scene_layer_->getActiveCameras()) {
                            if (cam) {
                                cam->setOrientationView(ui.edit_pos, final_q);
                                cam->updateMatrices();
                            }
                        }
                        scene_layer_->syncCameraPositionTargetUp();
                        scene_layer_->invalidateOrthoProjectionSync();
                        il.setCamerasFromScene();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Snap from camera##pose")) {
                    ui.edit_pos = pos;
                    // Decompose quaternion into yaw/pitch/roll (ZYX Euler)
                    const float sq = quat.w * quat.w;
                    const float sx = quat.x * quat.x;
                    const float sy = quat.y * quat.y;
                    const float sz = quat.z * quat.z;
                    ui.edit_pitch_deg = vne::math::radToDeg(
                        std::asin(vne::math::clamp(2.0f * (quat.w * quat.x - quat.z * quat.y), -1.0f, 1.0f)));
                    ui.edit_yaw_deg =
                        vne::math::radToDeg(std::atan2(2.0f * (quat.w * quat.y + quat.x * quat.z), sq - sx - sy + sz));
                    ui.edit_roll_deg =
                        vne::math::radToDeg(std::atan2(2.0f * (quat.w * quat.z + quat.x * quat.y), sq + sx - sy - sz));
                }
            }
        } else {
            ImGui::TextDisabled("No camera attached.");
        }
        ImGui::Spacing();
        if (ImGui::Button("Reset camera")) {
            il.resetCamera();
        }
    }

    renderMeshBrowser();
    renderLightingSettings();
    renderMeshTransform();
}

void InteractionSettingsLayer::renderCameraSettings() {
    if (!scene_layer_ || !interaction_layer_) {
        return;
    }
    auto& sl = *scene_layer_;
    auto& il = *interaction_layer_;
    auto& ui = uiSettings();

    if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen)) {
        int persp_idx = sl.uiSettings().use_perspective ? 0 : 1;
        const char* types[] = {"Perspective", "Orthographic"};
        if (ImGui::Combo("Type##cam", &persp_idx, types, 2)) {
            const bool use_persp = (persp_idx == 0);
            if (use_persp && !il.isManipulatorCompatibleWithCamera(true)) {
                ImGui::OpenPopup("ManipulatorIncompatible");
            } else {
                sl.syncCameraPositionTargetUp();
                sl.setUsePerspective(use_persp);
                il.setCamerasFromScene();
            }
        }
        if (ImGui::BeginPopupModal("ManipulatorIncompatible", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Ortho 2D controller requires Orthographic camera.");
            ImGui::Text("Switch to Perspective first, or change controller to Inspect.");
            if (ImGui::Button("OK")) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        bool proj_changed = false;
        if (sl.uiSettings().use_perspective) {
            if (ImGui::TreeNodeEx("Perspective", ImGuiTreeNodeFlags_DefaultOpen)) {
                proj_changed |= ImGui::SliderFloat("FOV##persp", &sl.uiSettings().fov, 10.f, 120.f, "%.0f deg");
                proj_changed |= ImGui::SliderFloat("Near##persp", &sl.uiSettings().near_plane, 0.01f, 10.f, "%.3f");
                proj_changed |= ImGui::SliderFloat("Far##persp", &sl.uiSettings().far_plane, 100.f, 5000.f, "%.0f");
                ImGui::TreePop();
            }
        } else {
            if (ImGui::TreeNodeEx("Orthographic", ImGuiTreeNodeFlags_DefaultOpen)) {
                proj_changed |=
                    ImGui::SliderFloat("Half extent##ortho", &sl.uiSettings().ortho_half, 0.5f, 50.f, "%.1f");
                proj_changed |= ImGui::SliderFloat("Near##ortho", &sl.uiSettings().ortho_near, -500.f, 500.f);
                proj_changed |= ImGui::SliderFloat("Far##ortho", &sl.uiSettings().ortho_far, -500.f, 500.f);
                ImGui::TreePop();
            }
        }

        if (proj_changed) {
            sl.rebuildCameras(sl.uiSettings().last_viewport_w, sl.uiSettings().last_viewport_h);
            il.setCamerasFromScene();
        }

        auto& sl_ui = sl.uiSettings();
        ImGui::Checkbox("Show view matrix", &sl_ui.show_view_matrix);
        ImGui::Checkbox("Show projection matrix", &sl_ui.show_projection_matrix);
        if (sl_ui.show_view_matrix && sl.getActiveCameraPtr(0)) {
            const vne::math::Mat4f view = sl.getActiveCameraPtr(0)->getViewMatrix();
            ImGui::Text("View matrix (column-major):");
            for (size_t row = 0; row < 4u; ++row) {
                ImGui::Text("%.4f  %.4f  %.4f  %.4f",
                            static_cast<double>(view[0][row]),
                            static_cast<double>(view[1][row]),
                            static_cast<double>(view[2][row]),
                            static_cast<double>(view[3][row]));
            }
        }
        if (sl_ui.show_projection_matrix && sl.getActiveCameraPtr(0)) {
            const vne::math::Mat4f proj = sl.getActiveCameraPtr(0)->getProjectionMatrix();
            ImGui::Text("Projection matrix (column-major):");
            for (size_t row = 0; row < 4u; ++row) {
                ImGui::Text("%.4f  %.4f  %.4f  %.4f",
                            static_cast<double>(proj[0][row]),
                            static_cast<double>(proj[1][row]),
                            static_cast<double>(proj[2][row]),
                            static_cast<double>(proj[3][row]));
            }
        }
    }
}

void InteractionSettingsLayer::renderManipulatorSettings() {
    if (!interaction_layer_ || !scene_layer_) {
        return;
    }
    auto& il = *interaction_layer_;
    auto& ui = uiSettings();
    const ControllerKind cur = il.getControllerKind();

    const bool window_appearing = ImGui::IsWindowAppearing();
    const bool controller_changed =
        !last_manip_synced_controller_kind_.has_value() || *last_manip_synced_controller_kind_ != cur;
    if (window_appearing || controller_changed) {
        if (auto* insp = il.getInspectController()) {
            auto& orb = insp->trackballManipulator();
            ui.rotation_enabled_insp = insp->isRotationEnabled();
            // Pan/zoom toggles have no public getters on Inspect3DController; keep ui_ values from user edits.
            ui.rotation_inertia_enabled_insp = orb.isRotationInertiaEnabled();
            ui.pan_inertia_enabled_insp = orb.isPanInertiaEnabled();
            ui.orbit_animation_enabled_insp = orb.isOrbitAnimationEnabled();
            ui.fit_anim_duration_insp = orb.getFitAnimationDuration();
            ui.trackball_rotation_scale_insp = orb.getTrackballRotationScale();
            ui.pivot_on_dbl_click_insp = insp->isPivotOnDoubleClickEnabled();
            using TPM = vne::interaction::TrackballProjectionMode;
            ui.trackball_proj_insp_idx = (orb.getTrackballProjectionMode() == TPM::eHyperbolic) ? 0 : 1;
        } else if (auto* nav = il.getNavController()) {
            ui.nav_rotation_mode_idx = static_cast<int>(nav->getRotationMode());
            ui.look_enabled_nav = nav->isLookEnabled();
            ui.move_enabled_nav = nav->isMoveEnabled();
            ui.zoom_enabled_nav = nav->isZoomEnabled();
            ui.move_speed = nav->getMoveSpeed();
            ui.mouse_sensitivity = nav->getMouseSensitivity();
            ui.sprint_mult = nav->getSprintMultiplier();
            ui.slow_mult = nav->getSlowMultiplier();
        } else if (auto* ortho = il.getOrtho2DController()) {
            ui.pan_inertia_enabled_ortho = ortho->ortho2DManipulator().isPanInertiaEnabled();
            ui.rotate_sensitivity_ortho = ortho->ortho2DManipulator().getRotationSensitivityDegreesPerPixel();
        }
        last_manip_synced_controller_kind_ = cur;
    }

    if (ImGui::CollapsingHeader("Controller", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* types[] = {"Inspect 3D", "Navigation 3D", "Ortho 2D"};
        const ControllerKind values[] = {
            ControllerKind::eInspect3D,
            ControllerKind::eNavigation,
            ControllerKind::eOrtho2D,
        };
        const auto count = std::size(types);
        int idx = 0;
        for (int i = 0; i < static_cast<int>(count); ++i) {
            if (values[i] == cur) {
                idx = i;
                break;
            }
        }
        const bool ortho_only = (cur == ControllerKind::eOrtho2D);
        const bool need_ortho = ortho_only && scene_layer_->uiSettings().use_perspective;
        if (need_ortho) {
            ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f), "Ortho 2D requires Orthographic camera");
        }
        if (ImGui::Combo("Type##ctrl", &idx, types, static_cast<int>(count))) {
            const ControllerKind new_kind = values[idx];
            if (new_kind == ControllerKind::eOrtho2D && scene_layer_->uiSettings().use_perspective) {
                ImGui::OpenPopup("Ortho2DNeedsOrthographicCamera");
            } else {
                // Push current UI policy into the layer before switching.
                SwitchPolicy pol;
                pol.reset_scene_scale = ui.on_switch_reset_scene_scale;
                pol.reset_rig_state = ui.on_switch_reset_rig_state;
                pol.reset_pose_to_default = ui.on_switch_reset_pose;
                il.setSwitchPolicy(pol);
                il.setControllerKind(new_kind);
                il.setCamerasFromScene();
            }
        }
        if (ImGui::BeginPopupModal("Ortho2DNeedsOrthographicCamera", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("Ortho 2D works only with Orthographic camera.");
            ImGui::Text("Switch camera to Orthographic first.");
            if (ImGui::Button("OK")) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (cur == ControllerKind::eNavigation) {
            if (auto* nav = il.getNavController()) {
                const int mode_from_controller = static_cast<int>(nav->getMode());
                if (mode_from_controller >= 0 && mode_from_controller <= 1) {
                    ui.nav_mode_idx = mode_from_controller;
                }
            }
            const char* modes[] = {"Fps", "Fly"};
            const vne::interaction::FreeLookMode modes_val[] = {vne::interaction::FreeLookMode::eFps,
                                                                vne::interaction::FreeLookMode::eFly};
            if (ImGui::Combo("Navigation mode##nav_sub", &ui.nav_mode_idx, modes, 2)) {
                il.setNavigationMode(modes_val[ui.nav_mode_idx]);
            }
        }

        ImGui::Spacing();
        switch (cur) {
            case ControllerKind::eInspect3D:
                ImGui::TextDisabled("LMB rotate (trackball)  RMB pan  Scroll zoom");
                break;
            case ControllerKind::eNavigation:
                ImGui::TextDisabled("RMB look, WASD/QE move, scroll zoom (FPS / Fly via Navigation mode)");
                break;
            case ControllerKind::eOrtho2D:
                ImGui::TextDisabled("LMB/RMB pan  Scroll zoom (no rotate)");
                break;
        }

        // Per-controller settings
        if (auto* insp = il.getInspectController()) {
            auto forEachInspect = [&](auto&& fn) {
                for (int i = 0; i < InteractionTestLayer::kMaxViewports; ++i) {
                    if (auto* ctrl = il.getInspectController(i)) {
                        fn(*ctrl);
                    }
                }
            };
            auto& orb = insp->trackballManipulator();
            if (ImGui::TreeNodeEx("Inspect Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                using OPM = vne::interaction::OrbitPivotMode;
                int pivot_idx = static_cast<int>(orb.getPivotMode());
                const char* pivot_names[] = {"COI (pan moves pivot)",
                                             "View center (pan end updates COI)",
                                             "Fixed world (pan translates eye+target)"};
                if (ImGui::Combo("Rotation pivot##insp", &pivot_idx, pivot_names, 3)) {
                    const auto mode = static_cast<OPM>(pivot_idx);
                    forEachInspect([&](auto& c) { c.trackballManipulator().setPivotMode(mode); });
                }
                if (ImGui::Checkbox("Rotation enabled##insp", &ui.rotation_enabled_insp)) {
                    forEachInspect([&](auto& c) { c.setRotationEnabled(ui.rotation_enabled_insp); });
                }
                {
                    using TPM = vne::interaction::TrackballProjectionMode;
                    const char* proj_names[] = {"Hyperbolic", "Rim"};
                    if (ImGui::Combo("Trackball projection##insp", &ui.trackball_proj_insp_idx, proj_names, 2)) {
                        const auto proj = ui.trackball_proj_insp_idx == 0 ? TPM::eHyperbolic : TPM::eRim;
                        forEachInspect([&](auto& c) { c.trackballManipulator().setTrackballProjectionMode(proj); });
                    }
                    ImGui::TextDisabled("Hyperbolic: cap + continuation; Rim: hemisphere + equatorial rim");
                }
                if (ImGui::Checkbox("Pan enabled##insp", &ui.pan_enabled_insp)) {
                    forEachInspect([&](auto& c) { c.setPanEnabled(ui.pan_enabled_insp); });
                }
                if (ImGui::Checkbox("Zoom enabled##insp", &ui.zoom_enabled_insp)) {
                    forEachInspect([&](auto& c) { c.setZoomEnabled(ui.zoom_enabled_insp); });
                }
                // Inertia
                ui.rotation_inertia_enabled_insp = orb.isRotationInertiaEnabled();
                if (ImGui::Checkbox("Rotation inertia##insp", &ui.rotation_inertia_enabled_insp)) {
                    forEachInspect([&](auto& c) {
                        c.trackballManipulator().setRotationInertiaEnabled(ui.rotation_inertia_enabled_insp);
                    });
                }
                ui.pan_inertia_enabled_insp = orb.isPanInertiaEnabled();
                if (ImGui::Checkbox("Pan inertia##insp", &ui.pan_inertia_enabled_insp)) {
                    forEachInspect(
                        [&](auto& c) { c.trackballManipulator().setPanInertiaEnabled(ui.pan_inertia_enabled_insp); });
                }
                // Animation
                ui.orbit_animation_enabled_insp = orb.isOrbitAnimationEnabled();
                if (ImGui::Checkbox("Fit/view animation##insp", &ui.orbit_animation_enabled_insp)) {
                    forEachInspect([&](auto& c) { c.setOrbitAnimationEnabled(ui.orbit_animation_enabled_insp); });
                }
                ui.fit_anim_duration_insp = orb.getFitAnimationDuration();
                if (ImGui::SliderFloat("Fit anim duration##insp", &ui.fit_anim_duration_insp, 0.f, 1.5f, "%.2f s")) {
                    forEachInspect(
                        [&](auto& c) { c.trackballManipulator().setFitAnimationDuration(ui.fit_anim_duration_insp); });
                }
                // Pivot on double-click
                ui.pivot_on_dbl_click_insp = insp->isPivotOnDoubleClickEnabled();
                if (ImGui::Checkbox("Pivot on double-click##insp", &ui.pivot_on_dbl_click_insp)) {
                    forEachInspect([&](auto& c) { c.setPivotOnDoubleClickEnabled(ui.pivot_on_dbl_click_insp); });
                }
                // Speeds
                float rs = orb.getRotationSpeed();
                if (ImGui::SliderFloat("Rotation speed##insp", &rs, 0.1f, 5.f)) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setRotationSpeed(rs); });
                }
                ui.trackball_rotation_scale_insp = orb.getTrackballRotationScale();
                if (ImGui::SliderFloat("Trackball rot scale##insp", &ui.trackball_rotation_scale_insp, 0.5f, 8.f)) {
                    forEachInspect([&](auto& c) {
                        c.trackballManipulator().setTrackballRotationScale(ui.trackball_rotation_scale_insp);
                    });
                }
                float ps = orb.getPanSpeed();
                if (ImGui::SliderFloat("Pan speed##insp", &ps, 0.1f, 10.f)) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setPanSpeed(ps); });
                }
                float zs = orb.getZoomSpeed();
                if (ImGui::SliderFloat("Zoom speed##insp", &zs, 1.01f, 1.5f, "%.3f")) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setZoomSpeed(zs); });
                }
                float fs = orb.getFovZoomSpeed();
                if (ImGui::SliderFloat("FOV zoom speed##insp", &fs, 1.01f, 1.2f, "%.3f")) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setFovZoomSpeed(fs); });
                }
                float rd = orb.getRotationDamping();
                if (ImGui::SliderFloat("Rotation damping##insp", &rd, 0.f, 20.f)) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setRotationDamping(rd); });
                }
                float pd = orb.getPanDamping();
                if (ImGui::SliderFloat("Pan damping##insp", &pd, 0.f, 20.f)) {
                    forEachInspect([&](auto& c) { c.trackballManipulator().setPanDamping(pd); });
                }
                ImGui::TreePop();
            }
        } else if (auto* nav = il.getNavController()) {
            auto forEachNav = [&](auto&& fn) {
                for (int i = 0; i < InteractionTestLayer::kMaxViewports; ++i) {
                    if (auto* ctrl = il.getNavController(i)) {
                        fn(*ctrl);
                    }
                }
            };
            if (ImGui::TreeNodeEx("Navigation Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                // Rotation mode
                {
                    using FLR = vne::interaction::FreeLookRotationMode;
                    const char* rot_modes[] = {"YawPitch (default)", "Trackball (virtual ball)"};
                    ui.nav_rotation_mode_idx = static_cast<int>(nav->getRotationMode());
                    if (ImGui::Combo("Look mode##nav", &ui.nav_rotation_mode_idx, rot_modes, 2)) {
                        const auto mode = ui.nav_rotation_mode_idx == 0 ? FLR::eYawPitch : FLR::eTrackball;
                        forEachNav([&](auto& c) { c.setRotationMode(mode); });
                    }
                }
                // DOF enables
                ui.look_enabled_nav = nav->isLookEnabled();
                if (ImGui::Checkbox("Look enabled##nav", &ui.look_enabled_nav)) {
                    forEachNav([&](auto& c) { c.setLookEnabled(ui.look_enabled_nav); });
                }
                ui.move_enabled_nav = nav->isMoveEnabled();
                if (ImGui::Checkbox("Move enabled##nav", &ui.move_enabled_nav)) {
                    forEachNav([&](auto& c) { c.setMoveEnabled(ui.move_enabled_nav); });
                }
                ui.zoom_enabled_nav = nav->isZoomEnabled();
                if (ImGui::Checkbox("Zoom enabled##nav", &ui.zoom_enabled_nav)) {
                    forEachNav([&](auto& c) { c.setZoomEnabled(ui.zoom_enabled_nav); });
                }
                // World up
                {
                    const char* up_names[] = {"Y-up (default)", "Z-up (CAD/scientific)"};
                    if (ImGui::Combo("World up##nav", &ui.nav_world_up_idx, up_names, 2)) {
                        const vne::math::Vec3f up_vec = (ui.nav_world_up_idx == 1) ? vne::math::Vec3f(0.f, 0.f, 1.f)
                                                                                   : vne::math::Vec3f(0.f, 1.f, 0.f);
                        forEachNav([&](auto& c) { c.freeLookManipulator().setWorldUp(up_vec); });
                    }
                }
                // Speeds
                ui.move_speed = nav->getMoveSpeed();
                if (ImGui::SliderFloat("Move speed##nav", &ui.move_speed, 0.5f, 20.f)) {
                    forEachNav([&](auto& c) { c.setMoveSpeed(ui.move_speed); });
                }
                ui.mouse_sensitivity = nav->getMouseSensitivity();
                if (ImGui::SliderFloat("Mouse sensitivity##nav", &ui.mouse_sensitivity, 0.05f, 0.5f)) {
                    forEachNav([&](auto& c) { c.setMouseSensitivity(ui.mouse_sensitivity); });
                }
                ui.sprint_mult = nav->getSprintMultiplier();
                if (ImGui::SliderFloat("Sprint multiplier##nav", &ui.sprint_mult, 1.f, 5.f)) {
                    forEachNav([&](auto& c) { c.setSprintMultiplier(ui.sprint_mult); });
                }
                ui.slow_mult = nav->getSlowMultiplier();
                if (ImGui::SliderFloat("Slow multiplier##nav", &ui.slow_mult, 0.1f, 1.f)) {
                    forEachNav([&](auto& c) { c.setSlowMultiplier(ui.slow_mult); });
                }
                if (ImGui::TreeNodeEx("Scroll zoom", ImGuiTreeNodeFlags_DefaultOpen)) {
                    float fl_z = nav->freeLookManipulator().getZoomSpeed();
                    if (ImGui::SliderFloat("Wheel zoom exponent##nav", &fl_z, 1.01f, 1.5f, "%.3f")) {
                        forEachNav([&](auto& c) { c.freeLookManipulator().setZoomSpeed(fl_z); });
                    }
                    ImGui::TextDisabled("Scroll wheel zoom is handled by FreeLookManipulator.");
                    ImGui::TreePop();
                }
                // Debug overlay: live camera state so movement direction can be verified.
                if (ImGui::TreeNode("Camera debug##nav")) {
                    const auto pos = il.cameraPosition();
                    const auto tgt = il.cameraTarget();
                    constexpr float kEps = vne::math::kFloatEpsilon;
                    const float kEpsSq = kEps * kEps;

                    ImGui::Text("Pos:   (%.2f, %.2f, %.2f)",
                                static_cast<double>(pos.x()),
                                static_cast<double>(pos.y()),
                                static_cast<double>(pos.z()));
                    ImGui::Text("Tgt:   (%.2f, %.2f, %.2f)",
                                static_cast<double>(tgt.x()),
                                static_cast<double>(tgt.y()),
                                static_cast<double>(tgt.z()));

                    const vne::math::Vec3f fwd_vec = tgt - pos;
                    if (fwd_vec.lengthSquared() < kEpsSq) {
                        ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f),
                                           "Forward: degenerate (eye ≈ target); W/S axis undefined.");
                        ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f), "Right:   (not computed)");
                    } else {
                        const vne::math::Vec3f fwd = fwd_vec.normalized();
                        const vne::math::Vec3f up_candidates[3] = {
                            {0.f, 1.f, 0.f},
                            {1.f, 0.f, 0.f},
                            {0.f, 0.f, 1.f},
                        };
                        vne::math::Vec3f right_raw{};
                        int up_pick = -1;
                        for (int i = 0; i < 3; ++i) {
                            const vne::math::Vec3f r = fwd.cross(up_candidates[static_cast<size_t>(i)]);
                            if (r.lengthSquared() >= kEpsSq) {
                                right_raw = r;
                                up_pick = i;
                                break;
                            }
                        }
                        ImGui::Text("Fwd:   (%.2f, %.2f, %.2f)  [W moves this way]",
                                    static_cast<double>(fwd.x()),
                                    static_cast<double>(fwd.y()),
                                    static_cast<double>(fwd.z()));
                        if (up_pick < 0) {
                            ImGui::TextColored(ImVec4(1.f, 0.4f, 0.4f, 1.f),
                                               "Right: could not build (unexpected); check math.");
                        } else {
                            const vne::math::Vec3f right_v = right_raw.normalized();
                            ImGui::Text("Right: (%.2f, %.2f, %.2f)  [D moves this way]",
                                        static_cast<double>(right_v.x()),
                                        static_cast<double>(right_v.y()),
                                        static_cast<double>(right_v.z()));
                            if (up_pick != 0) {
                                ImGui::TextDisabled(
                                    "Right used fallback ref up (world +Y ∥ view); shown axis is for display only.");
                            }
                        }
                    }
                    ImGui::TextDisabled("Press W/S/A/D and watch values change.");
                    ImGui::TreePop();
                }
                ImGui::TreePop();
            }
        } else if (auto* ortho = il.getOrtho2DController()) {
            auto forEachOrtho = [&](auto&& fn) {
                for (int i = 0; i < InteractionTestLayer::kMaxViewports; ++i) {
                    if (auto* ctrl = il.getOrtho2DController(i)) {
                        fn(*ctrl);
                    }
                }
            };
            auto& opz = ortho->ortho2DManipulator();
            if (ImGui::TreeNodeEx("Ortho 2D Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
                // View direction presets
                ImGui::TextDisabled("View direction:");
                using VD = vne::interaction::ViewDirection;
                struct {
                    const char* label;
                    VD dir;
                } vd_presets[] = {
                    {"Front", VD::eFront},
                    {"Back", VD::eBack},
                    {"Left", VD::eLeft},
                    {"Right", VD::eRight},
                    {"Top", VD::eTop},
                    {"Bottom", VD::eBottom},
                };
                for (auto& vdp : vd_presets) {
                    if (ImGui::Button(vdp.label)) {
                        forEachOrtho([&](auto& c) { c.setViewDirection(vdp.dir); });
                    }
                    ImGui::SameLine();
                }
                ImGui::NewLine();
                // DOF
                bool rot_en = ortho->isRotationEnabled();
                if (ImGui::Checkbox("Rotation enabled##ortho", &rot_en)) {
                    forEachOrtho([&](auto& c) { c.setRotationEnabled(rot_en); });
                }
                // Pan inertia
                ui.pan_inertia_enabled_ortho = opz.isPanInertiaEnabled();
                if (ImGui::Checkbox("Pan inertia##ortho", &ui.pan_inertia_enabled_ortho)) {
                    forEachOrtho([&](auto& c) { c.setPanInertiaEnabled(ui.pan_inertia_enabled_ortho); });
                }
                // Speeds
                float zs = opz.getZoomSpeed();
                if (ImGui::SliderFloat("Zoom speed##ortho", &zs, 1.01f, 1.5f, "%.3f")) {
                    forEachOrtho([&](auto& c) { c.ortho2DManipulator().setZoomSpeed(zs); });
                }
                float pd = opz.getPanDamping();
                if (ImGui::SliderFloat("Pan damping##ortho", &pd, 0.f, 20.f)) {
                    forEachOrtho([&](auto& c) { c.ortho2DManipulator().setPanDamping(pd); });
                }
                ui.rotate_sensitivity_ortho = opz.getRotationSensitivityDegreesPerPixel();
                if (ImGui::SliderFloat("Rotate sensitivity##ortho",
                                       &ui.rotate_sensitivity_ortho,
                                       0.05f,
                                       3.f,
                                       "%.2f deg/px")) {
                    forEachOrtho([&](auto& c) { c.setRotateSensitivity(ui.rotate_sensitivity_ortho); });
                }
                // World units per pixel readout
                ImGui::Spacing();
                ImGui::Text("World units/pixel: %.4f", static_cast<double>(ortho->getWorldUnitsPerPixel()));
                ImGui::TreePop();
            }
        }
    }
}

void InteractionSettingsLayer::renderMeshBrowser() {
    if (ImGui::CollapsingHeader("Mesh Browser", ImGuiTreeNodeFlags_DefaultOpen)) {
#ifndef VNE_TESTBED_VNEIO
        ImGui::TextDisabled("(mesh loading requires vneio)");
        return;
#else
        if (meshes_dir_.empty()) {
            ImGui::TextDisabled("No meshes directory set.");
            return;
        }

        if (mesh_layer_ && !mesh_layer_->getMeshPath().empty()) {
            std::filesystem::path cur(mesh_layer_->getMeshPath());
            ImGui::TextDisabled("Loaded: %s", cur.filename().string().c_str());
        } else {
            ImGui::TextDisabled("No mesh loaded.");
        }

        ImGui::Spacing();
        ImGui::TextDisabled("Click to load  |  Drag to viewport");
        ImGui::Separator();

        if (mesh_files_.empty()) {
            ImGui::TextDisabled("No mesh files found in:");
            ImGui::TextWrapped("%s", meshes_dir_.c_str());
            return;
        }

        const float list_height = std::min(static_cast<float>(mesh_files_.size()) * 22.0f + 8.0f, 200.0f);
        ImGui::BeginChild("MeshFileList", ImVec2(0.0f, list_height), true);
        for (int i = 0; i < static_cast<int>(mesh_files_.size()); ++i) {
            const auto& p = mesh_files_[static_cast<size_t>(i)];
            const std::string fname = p.filename().string();
            const bool selected = (i == selected_mesh_idx_);

            ImGui::PushID(i);
            if (ImGui::Selectable(fname.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick)) {
                selected_mesh_idx_ = i;
                loadMesh(p);
            }

            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                const std::string full = p.string();
                ImGui::SetDragDropPayload("VNE_MESH_PATH", full.c_str(), full.size() + 1u, ImGuiCond_Once);
                ImGui::Text("Load: %s", fname.c_str());
                ImGui::EndDragDropSource();
            }

            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(p.string().c_str());
                ImGui::EndTooltip();
            }

            ImGui::PopID();
        }
        ImGui::EndChild();
#endif
    }
}

void InteractionSettingsLayer::renderLightingSettings() {
#ifdef VNE_TESTBED_VNEIO
    if (!mesh_layer_) {
        return;
    }
    auto amb = mesh_layer_->getAmbientLight();
    auto dir = mesh_layer_->getDirectionalLight();

    if (ImGui::CollapsingHeader("Lighting", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (amb && ImGui::TreeNodeEx("Ambient", ImGuiTreeNodeFlags_DefaultOpen)) {
            vne::math::Vec3f ac = amb->getColor();
            float ambCol[3] = {ac.x(), ac.y(), ac.z()};
            if (ImGui::ColorEdit3("Color##amb", ambCol)) {
                amb->setColor({ambCol[0], ambCol[1], ambCol[2]});
            }
            float ambI = amb->getIntensity();
            if (ImGui::SliderFloat("Intensity##amb", &ambI, 0.0f, 2.0f)) {
                amb->setIntensity(ambI);
            }
            ImGui::TreePop();
        }

        if (dir && ImGui::TreeNodeEx("Directional Light", ImGuiTreeNodeFlags_DefaultOpen)) {
            bool enabled = dir->isEnabled();
            if (ImGui::Checkbox("Enabled##dir", &enabled)) {
                dir->setEnabled(enabled);
            }
            if (enabled) {
                vne::math::Vec3f dc = dir->getColor();
                float dirCol[3] = {dc.x(), dc.y(), dc.z()};
                if (ImGui::ColorEdit3("Color##dir", dirCol)) {
                    dir->setColor({dirCol[0], dirCol[1], dirCol[2]});
                }
                float dirI = dir->getIntensity();
                if (ImGui::SliderFloat("Intensity##dir", &dirI, 0.0f, 5.0f)) {
                    dir->setIntensity(dirI);
                }
                vne::math::Vec3f dd = dir->getDirection();
                float dirDir[3] = {dd.x(), dd.y(), dd.z()};
                if (ImGui::SliderFloat3("Direction##dir", dirDir, -1.0f, 1.0f)) {
                    dir->setDirection({dirDir[0], dirDir[1], dirDir[2]});
                }
                ImGui::Spacing();
                ImGui::TextDisabled("Presets:");
                ImGui::SameLine();
                if (ImGui::SmallButton("Top")) {
                    dir->setDirection({0.0f, -1.0f, 0.0f});
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("Front")) {
                    dir->setDirection({0.0f, 0.0f, -1.0f});
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("3/4")) {
                    dir->setDirection({-0.4f, -1.0f, -0.6f});
                }
            }
            ImGui::TreePop();
        }

        int ptIdx = 0;
        for (const auto& light : mesh_layer_->getSceneState().getLights()) {
            if (!light || light->getLightType() != vne::scene::LightType::ePoint) {
                continue;
            }
            const std::string label = std::string("Point Light ") + std::to_string(ptIdx);
            if (ImGui::TreeNodeEx(label.c_str())) {
                bool ptEn = light->isEnabled();
                const std::string enLabel = std::string("Enabled##pt") + std::to_string(ptIdx);
                if (ImGui::Checkbox(enLabel.c_str(), &ptEn)) {
                    light->setEnabled(ptEn);
                }
                vne::math::Vec3f pc = light->getColor();
                float ptCol[3] = {pc.x(), pc.y(), pc.z()};
                const std::string colLabel = std::string("Color##pt") + std::to_string(ptIdx);
                if (ImGui::ColorEdit3(colLabel.c_str(), ptCol)) {
                    light->setColor({ptCol[0], ptCol[1], ptCol[2]});
                }
                float ptI = light->getIntensity();
                const std::string intLabel = std::string("Intensity##pt") + std::to_string(ptIdx);
                if (ImGui::SliderFloat(intLabel.c_str(), &ptI, 0.0f, 5.0f)) {
                    light->setIntensity(ptI);
                }
                ImGui::TreePop();
            }
            ++ptIdx;
        }
    }
#endif
}

void InteractionSettingsLayer::renderMeshTransform() {
#ifdef VNE_TESTBED_VNEIO
    if (!mesh_layer_) {
        return;
    }
    if (ImGui::CollapsingHeader("Mesh Transform")) {
        float scale = mesh_layer_->getUniformScale();
        if (ImGui::SliderFloat("Scale##mesh", &scale, 0.001f, 10.0f, "%.3f")) {
            mesh_layer_->setUniformScale(scale);
        }

        if (ImGui::Button("Auto-fit")) {
            const float* mn = mesh_layer_->getAabbMin();
            const float* mx = mesh_layer_->getAabbMax();
            float ext = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const float half = (mx[k] - mn[k]) * 0.5f;
                if (half > ext) {
                    ext = half;
                }
            }
            static constexpr float kFitRadius = 1.5f;
            if (ext > 1e-6f) {
                mesh_layer_->setUniformScale(kFitRadius / ext);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset scale")) {
            mesh_layer_->setUniformScale(1.0f);
        }

        const float* mn = mesh_layer_->getAabbMin();
        const float* mx = mesh_layer_->getAabbMax();
        ImGui::TextDisabled("AABB min: %.2f %.2f %.2f",
                            static_cast<double>(mn[0]),
                            static_cast<double>(mn[1]),
                            static_cast<double>(mn[2]));
        ImGui::TextDisabled("AABB max: %.2f %.2f %.2f",
                            static_cast<double>(mx[0]),
                            static_cast<double>(mx[1]),
                            static_cast<double>(mx[2]));
    }
#endif
}

#endif  // VNE_TESTBED_IMGUI

// ---------------------------------------------------------------------------
// Demo registration
// ---------------------------------------------------------------------------

void registerTestInteractionDemo(vne::testbed::Application& app) {
    auto* scene = new BaseSceneLayer("TestInteractionBaseSceneLayer");
    app.getLayerStack().pushLayer(std::unique_ptr<BaseSceneLayer>(scene), app.getAppContext());

    auto* interaction = new InteractionTestLayer();
    interaction->setSceneLayer(scene);
    app.getLayerStack().pushLayer(std::unique_ptr<InteractionTestLayer>(interaction), app.getAppContext());

#ifdef VNE_TESTBED_VNEIO
    auto* mesh_layer = new vne::testbed::MeshLayer();
    mesh_layer->setMeshPath(vne::samples::common::getTestdataPath("resources/meshes/box.ply"));
    mesh_layer->setCameraProvider([scene](int i) { return scene->getActiveCamera(i); });
    mesh_layer->setRenderSortKey(10);
    app.getLayerStack().pushLayer(std::unique_ptr<vne::testbed::MeshLayer>(mesh_layer), app.getAppContext());
#endif

#ifdef VNE_TESTBED_IMGUI
    auto* settings = new InteractionSettingsLayer();
    auto* imgui = dynamic_cast<vne::testbed::ImGuiLayer*>(app.getLayerStack().findLayerByName("ImGuiLayer"));
    if (imgui) {
        settings->setImGuiLayer(imgui);
        interaction->setImGuiLayer(imgui);
    }
    settings->setInteractionLayer(interaction);
    settings->setSceneLayer(scene);

#ifdef VNE_TESTBED_VNEIO
    settings->setMeshLayer(mesh_layer);
    settings->setMeshesDir(vne::samples::common::getTestdataPath("resources/meshes"));
    interaction->setMeshLayer(mesh_layer);
#endif

    app.getLayerStack().pushLayer(std::unique_ptr<InteractionSettingsLayer>(settings), app.getAppContext());
#endif
}

VNETESTBED_REGISTER_DEMO("test_interaction", registerTestInteractionDemo)

}  // namespace vne::samples

#endif  // VNE_TESTBED_INTERACTION
