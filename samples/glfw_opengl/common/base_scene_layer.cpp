/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   February 2026
 *
 * Autodoc:   yes
 *
 * ----------------------------------------------------------------------
 */

#include "base_scene_layer.h"

#include <vertexnova/math/core/core.h>

#include "vertexnova/events/types.h"
#include "vertexnova/events/mouse_event.h"
#include "vertexnova/events/window_event.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace {

constexpr int kWidth = 1280;
constexpr int kHight = 720;

static constexpr int kMaxViewports = 4;
constexpr int kGridLines = 20;
constexpr float kGridSpacing = 1.0f;
constexpr float kGridHalf = kGridLines * kGridSpacing * 0.5f;
/// Ortho half heights closer than this are the same zoom level.
constexpr float kOrthoHalfTolerance = 1.0e-4f;

#ifdef VNE_TESTBED_INTERACTION
constexpr double kFixedDt = 0.016;
#endif

}  // namespace

// ---------------------------------------------------------------------------
// BaseSceneLayer
// ---------------------------------------------------------------------------

BaseSceneLayer::BaseSceneLayer(const char* name)
    : vne::testbed::ILayer(name) {}

void BaseSceneLayer::onAttach(vne::testbed::AppContext& app_context) {
    buildCameras(kWidth, kHight);
    scene_state_.setActiveCamera(ui_settings_.use_perspective
                                     ? std::static_pointer_cast<vne::scene::ICamera>(camera_persp_[0])
                                     : std::static_pointer_cast<vne::scene::ICamera>(cameras_ortho_[0]));
    debug_draw_ = app_context.debugDraw;
}

void BaseSceneLayer::onDetach() {
    debug_draw_ = nullptr;
    scene_state_.setActiveCamera(nullptr);
    camera_persp_.clear();
    cameras_ortho_.clear();
}

void BaseSceneLayer::onUpdate(float /*dt*/) {
    // Update only the active projection family each frame.
    // syncCameraPositionTargetUp() copies the active camera pose into ui_settings_;
    // the inactive family is refreshed on projection switch / rebuild via
    // setUsePerspective() / rebuildCameras().
    if (ui_settings_.use_perspective) {
        for (auto& cam : camera_persp_) {
            if (cam) {
                cam->updateMatrices();
            }
        }
    } else {
        for (auto& cam : cameras_ortho_) {
            if (cam) {
                cam->updateMatrices();
            }
        }
        // Keep ortho_half in sync with any interaction-driven bound changes so UI sliders
        // always reflect the real zoom level and don't overwrite it on next slider touch.
        syncOrthoExtentsFromCamera();
    }
}

void BaseSceneLayer::onRender(const vne::testbed::RenderContext& render_context) {
    const int idx = (render_context.active_viewport_index >= 0 && render_context.active_viewport_index < kMaxViewports)
                        ? render_context.active_viewport_index
                        : 0;
    vne::scene::ICamera* camera = getActiveCameraPtr(idx);
    if (!camera || !debug_draw_) {
        return;
    }
    if (render_context.frame_info.width > 0 && render_context.frame_info.height > 0) {
        ui_settings_.last_viewport_w = render_context.frame_info.width;
        ui_settings_.last_viewport_h = render_context.frame_info.height;
        const float aspect =
            static_cast<float>(render_context.frame_info.width) / static_cast<float>(render_context.frame_info.height);
        if (ui_settings_.use_perspective) {
            if (auto* p = dynamic_cast<vne::scene::PerspectiveCamera*>(camera)) {
                p->setAspectRatio(aspect);
                p->updateProjectionMatrix();
            }
        } else {
            if (auto* o = dynamic_cast<vne::scene::OrthographicCamera*>(camera)) {
                const int vp_w = render_context.frame_info.width;
                const int vp_h = render_context.frame_info.height;
                auto& sync = ortho_proj_sync_[static_cast<size_t>(idx)];

                const bool first = sync.vp_w < 0;
                const float live_half_y = o->getHeight() * 0.5f;
                const bool zoomed = !first && std::fabs(live_half_y - sync.applied_half_y) > kOrthoHalfTolerance;
                const bool slider_moved = !first && ui_settings_.ortho_half != sync.half;
                const bool settings_changed = first || slider_moved || ui_settings_.show_grid != sync.show_grid;
                const bool reshaped = vp_w != sync.vp_w || vp_h != sync.vp_h
                                      || ui_settings_.ortho_near != sync.near_plane
                                      || ui_settings_.ortho_far != sync.far_plane;
                if (settings_changed || reshaped) {
                    // A resize or near/far change keeps the user's zoom; anything else fits from the settings.
                    const bool keep_zoom = !settings_changed && zoomed;
                    // The slider applies to every viewport. Otherwise each one keeps its own extent: the slider
                    // also follows viewport 0's zoom, which must not reach the other viewports.
                    if (first || slider_moved) {
                        sync.fit_half = ui_settings_.ortho_half;
                    } else if (settings_changed && zoomed) {
                        sync.fit_half = live_half_y;
                    }
                    float half_y = keep_zoom ? live_half_y : sync.fit_half;
                    float half_x = half_y * aspect;
                    if (!keep_zoom && ui_settings_.show_grid) {
                        // Expand the extents so the full ground grid (XZ at y=0) stays inside the frustum for the
                        // current eye orientation; avoids clipping corners when ortho_half is small.
                        const vne::math::Mat4f vm = o->getViewMatrix();
                        float max_abs_x = 0.f;
                        float max_abs_y = 0.f;
                        const float g = kGridHalf;
                        const std::array<vne::math::Vec3f, 4> corners = {
                            vne::math::Vec3f{-g, 0.f, -g},
                            vne::math::Vec3f{-g, 0.f, g},
                            vne::math::Vec3f{g, 0.f, -g},
                            vne::math::Vec3f{g, 0.f, g},
                        };
                        for (const auto& c : corners) {
                            const vne::math::Vec4f p = vm * vne::math::Vec4f(c.x(), c.y(), c.z(), 1.f);
                            max_abs_x = std::max(max_abs_x, std::fabs(p.x()));
                            max_abs_y = std::max(max_abs_y, std::fabs(p.y()));
                        }
                        half_x = std::max(half_x, max_abs_x);
                        half_y = std::max(half_y, max_abs_y);
                    }
                    o->setBounds(-half_x, half_x, -half_y, half_y, ui_settings_.ortho_near, ui_settings_.ortho_far);
                    o->updateProjectionMatrix();
                    sync.vp_w = vp_w;
                    sync.vp_h = vp_h;
                    sync.half = ui_settings_.ortho_half;
                    sync.near_plane = ui_settings_.ortho_near;
                    sync.far_plane = ui_settings_.ortho_far;
                    sync.show_grid = ui_settings_.show_grid;
                    if (!keep_zoom) {
                        sync.applied_half_y = half_y;
                    }
                    sync.seen_half_y = half_y;
                }
            }
        }
    }

    debug_draw_->setViewProjectionMatrix(camera->getViewProjectionMatrix());
    if (ui_settings_.show_grid) {
        drawGrid();
    }
    if (ui_settings_.show_axes) {
        drawAxes();
    }
    debug_draw_->flush();
}

std::shared_ptr<vne::scene::ICamera> BaseSceneLayer::getActiveCamera(int index) const {
    const auto i = static_cast<size_t>(index >= 0 && index < kMaxViewports ? index : 0);
    if (ui_settings_.use_perspective) {
        if (i < camera_persp_.size() && camera_persp_[i]) {
            return camera_persp_[i];
        }
    } else if (i < cameras_ortho_.size() && cameras_ortho_[i]) {
        return cameras_ortho_[i];
    }
    return nullptr;
}

vne::scene::ICamera* BaseSceneLayer::getActiveCameraPtr(int index) const {
    return getActiveCamera(index).get();
}

std::vector<std::shared_ptr<vne::scene::ICamera>> BaseSceneLayer::getActiveCameras() const {
    std::vector<std::shared_ptr<vne::scene::ICamera>> out;
    if (ui_settings_.use_perspective) {
        for (const auto& c : camera_persp_) {
            if (c) {
                out.push_back(c);
            }
        }
    } else {
        for (const auto& c : cameras_ortho_) {
            if (c) {
                out.push_back(c);
            }
        }
    }
    return out;
}

void BaseSceneLayer::setUsePerspective(bool use_persp) {
    if (ui_settings_.use_perspective == use_persp) {
        return;
    }
    // Snapshot the live ortho extents before leaving ortho mode so we don't revert to stale UI values.
    if (!ui_settings_.use_perspective) {
        syncOrthoExtentsFromCamera();
    }
    syncCameraPositionTargetUp();
    const vne::math::Vec3f pos = ui_settings_.cam_position;
    const vne::math::Vec3f tgt = ui_settings_.cam_target;
    const vne::math::Vec3f up = ui_settings_.cam_up;
    ui_settings_.use_perspective = use_persp;
    if (ui_settings_.use_perspective) {
        for (auto& c : camera_persp_) {
            if (c) {
                c->setSceneScale(1.0f);  // clear accumulated SceneScale zoom
                c->setPosition(pos);
                c->setTarget(tgt);
                c->setUp(up);
                c->updateMatrices();
            }
        }
    } else {
        for (auto& c : cameras_ortho_) {
            if (c) {
                c->setSceneScale(1.0f);  // clear accumulated SceneScale zoom
                c->setPosition(pos);
                c->setTarget(tgt);
                c->setUp(up);
                c->updateMatrices();
            }
        }
        invalidateOrthoProjectionSync();
    }
    scene_state_.setActiveCamera(ui_settings_.use_perspective
                                     ? std::static_pointer_cast<vne::scene::ICamera>(camera_persp_[0])
                                     : std::static_pointer_cast<vne::scene::ICamera>(cameras_ortho_[0]));
}

void BaseSceneLayer::syncCameraPositionTargetUp() {
    vne::scene::ICamera* active = getActiveCameraPtr(0);
    if (!active) {
        return;
    }
    ui_settings_.cam_position = active->getPosition();
    ui_settings_.cam_target = active->getTarget();
    ui_settings_.cam_up = active->getUp();
}

void BaseSceneLayer::syncOrthoExtentsFromCamera() {
    if (ortho_proj_sync_.empty() || ortho_proj_sync_[0].vp_w < 0) {
        return;
    }
    auto* o = dynamic_cast<vne::scene::OrthographicCamera*>(getActiveCameraPtr(0));
    if (!o) {
        return;
    }
    const float live_half = o->getHeight() * 0.5f;
    // Only a change made on the camera is copied, so a slider edit is not overwritten before it is applied.
    if (live_half <= 0.0f || std::fabs(live_half - ortho_proj_sync_[0].seen_half_y) <= kOrthoHalfTolerance) {
        return;
    }
    ui_settings_.ortho_half = live_half;
    ortho_proj_sync_[0].seen_half_y = live_half;
    // The new slider value is not a settings change: no viewport should refit because of it.
    for (auto& sync : ortho_proj_sync_) {
        sync.half = live_half;
    }
}

void BaseSceneLayer::invalidateOrthoProjectionSync() {
    ortho_proj_sync_.assign(static_cast<size_t>(kMaxViewports), OrthoProjSync{});
}

void BaseSceneLayer::rebuildCameras(int w, int h) {
    buildCameras(w, h);
    scene_state_.setActiveCamera(ui_settings_.use_perspective
                                     ? std::static_pointer_cast<vne::scene::ICamera>(camera_persp_[0])
                                     : std::static_pointer_cast<vne::scene::ICamera>(cameras_ortho_[0]));
}

void BaseSceneLayer::buildCameras(int w, int h) {
    const float aspect = (h > 0) ? (static_cast<float>(w) / static_cast<float>(h)) : (16.0f / 9.0f);
    camera_persp_.resize(static_cast<size_t>(kMaxViewports));
    cameras_ortho_.resize(static_cast<size_t>(kMaxViewports));
    const vne::math::Vec3f pos = ui_settings_.cam_position;
    const vne::math::Vec3f tgt = ui_settings_.cam_target;
    const vne::math::Vec3f up = ui_settings_.cam_up;
    for (int i = 0; i < kMaxViewports; ++i) {
        auto persp = std::make_shared<vne::scene::PerspectiveCamera>(ui_settings_.fov,
                                                                     static_cast<float>(w),
                                                                     static_cast<float>(h),
                                                                     ui_settings_.near_plane,
                                                                     ui_settings_.far_plane,
                                                                     "BaseCamera" + std::to_string(i));
        persp->setPosition(pos);
        persp->setTarget(tgt);
        persp->setUp(up);
        persp->setGraphicsApi(vne::math::GraphicsApi::eOpenGL);
        persp->updateMatrices();
        camera_persp_[static_cast<size_t>(i)] = std::move(persp);

        const float hw = ui_settings_.ortho_half * aspect;
        auto ortho = std::make_shared<vne::scene::OrthographicCamera>(-hw,
                                                                      hw,
                                                                      -ui_settings_.ortho_half,
                                                                      ui_settings_.ortho_half,
                                                                      ui_settings_.ortho_near,
                                                                      ui_settings_.ortho_far,
                                                                      "OrthoCamera" + std::to_string(i));
        ortho->setPosition(pos);
        ortho->setTarget(tgt);
        ortho->setUp(up);
        ortho->setGraphicsApi(vne::math::GraphicsApi::eOpenGL);
        ortho->updateMatrices();
        cameras_ortho_[static_cast<size_t>(i)] = std::move(ortho);
    }

    // The new cameras are fitted from the settings on their next render.
    invalidateOrthoProjectionSync();
}

void BaseSceneLayer::drawGrid() const {
    // Lighter than viewport clear (#4A4A4C) so grid is visible
    const vne::math::Vec3f col{0.50f, 0.50f, 0.52f};
    for (int i = -kGridLines; i <= kGridLines; ++i) {
        const float t = static_cast<float>(i) * kGridSpacing;
        debug_draw_->line({t, 0.0f, -kGridHalf}, {t, 0.0f, kGridHalf}, col);
        debug_draw_->line({-kGridHalf, 0.0f, t}, {kGridHalf, 0.0f, t}, col);
    }
}

void BaseSceneLayer::drawAxes() const {
    const float len = kGridHalf;
    debug_draw_->line({0.f, 0.f, 0.f}, {len, 0.f, 0.f}, {1.0f, 0.15f, 0.15f});  // +X red
    debug_draw_->line({0.f, 0.f, 0.f}, {0.f, len, 0.f}, {0.15f, 1.0f, 0.15f});  // +Y green
    debug_draw_->line({0.f, 0.f, 0.f}, {0.f, 0.f, len}, {0.15f, 0.15f, 1.0f});  // +Z blue
}

// ---------------------------------------------------------------------------
// BaseInteractionLayer
// ---------------------------------------------------------------------------
#ifdef VNE_TESTBED_INTERACTION

BaseInteractionLayer::BaseInteractionLayer(const char* name)
    : vne::testbed::ILayer(name) {
    controllers_.resize(static_cast<size_t>(kMaxViewports));
}

void BaseInteractionLayer::setCamera(std::shared_ptr<vne::scene::ICamera> camera) {
    if (!controllers_.empty()) {
        controllers_[0].setCamera(std::move(camera));
    }
}

void BaseInteractionLayer::setSceneLayer(const BaseSceneLayer* scene) {
    if (scene) {
        setCameras(scene->getActiveCameras());
    }
}

void BaseInteractionLayer::setCameras(const std::vector<std::shared_ptr<vne::scene::PerspectiveCamera>>& cameras) {
    for (size_t i = 0; i < cameras.size() && i < controllers_.size(); ++i) {
        if (cameras[i]) {
            controllers_[i].setCamera(cameras[i]);
        }
    }
}

void BaseInteractionLayer::setCameras(const std::vector<std::shared_ptr<vne::scene::ICamera>>& cameras) {
    for (size_t i = 0; i < cameras.size() && i < controllers_.size(); ++i) {
        if (cameras[i]) {
            controllers_[i].setCamera(cameras[i]);
        }
    }
}

#ifdef VNE_TESTBED_IMGUI
void BaseInteractionLayer::setImGuiLayer(vne::testbed::ImGuiLayer* layer) {
    imgui_layer_ = layer;
}
#endif

void BaseInteractionLayer::setInteractionEnabled(bool enabled) {
    interaction_enabled_ = enabled;
}

bool BaseInteractionLayer::getInteractionEnabled() const {
    return interaction_enabled_;
}

void BaseInteractionLayer::onAttach(vne::testbed::AppContext& app_context) {
    const float vpw = app_context.window ? static_cast<float>(app_context.window->getWidth()) : kWidth;
    const float vph = app_context.window ? static_cast<float>(app_context.window->getHeight()) : kHight;
    for (auto& ctrl : controllers_) {
        ctrl.onResize(vpw, vph);
    }
}

void BaseInteractionLayer::onDetach() {}

void BaseInteractionLayer::onUpdate(float dt) {
#ifdef VNE_TESTBED_IMGUI
    if (imgui_layer_) {
        const int n = static_cast<int>(controllers_.size());
        for (int i = 0; i < n; ++i) {
            float min_x = 0.0f;
            float min_y = 0.0f;
            float max_x = 0.0f;
            float max_y = 0.0f;
            if (imgui_layer_->getViewportRect(i, min_x, min_y, max_x, max_y)) {
                const float vp_w = max_x - min_x;
                const float vp_h = max_y - min_y;
                controllers_[static_cast<size_t>(i)].onResize(vp_w, vp_h);
            }
        }
    }
#endif
    for (auto& ctrl : controllers_) {
        ctrl.onUpdate(static_cast<double>(dt));
    }
}

void BaseInteractionLayer::onEvent(const vne::events::Event& event) {
    if (!interaction_enabled_ || controllers_.empty()) {
        return;
    }
    if (event.type() == vne::events::EventType::eWindowResize) {
        const auto& e = static_cast<const vne::events::WindowResizeEvent&>(event);
        const auto vpw = static_cast<float>(e.width());
        const auto vph = static_cast<float>(e.height());
        for (auto& ctrl : controllers_) {
            ctrl.onResize(vpw, vph);
        }
        return;
    }
    auto check_x = static_cast<float>(last_x_);
    auto check_y = static_cast<float>(last_y_);
    if (event.type() == vne::events::EventType::eMouseMoved) {
        const auto& e = static_cast<const vne::events::MouseMovedEvent&>(event);
        check_x = static_cast<float>(e.x());
        check_y = static_cast<float>(e.y());
    }
    int viewport_index = 0;
#ifdef VNE_TESTBED_IMGUI
    if (imgui_layer_) {
        const int idx = imgui_layer_->getHoveredViewportIndex(check_x, check_y);
        if (idx < 0) {
            return;
        }
        viewport_index = idx;
        float vp_min_x = 0.0f;
        float vp_min_y = 0.0f;
        float vp_max_x = 0.0f;
        float vp_max_y = 0.0f;
        if (imgui_layer_->getViewportRect(viewport_index, vp_min_x, vp_min_y, vp_max_x, vp_max_y)) {
            const auto vi = static_cast<size_t>(viewport_index);
            if (vi < controllers_.size()) {
                controllers_[vi].onResize(vp_max_x - vp_min_x, vp_max_y - vp_min_y);
            }
        }
    }
#endif
    const auto vi = static_cast<size_t>(viewport_index);
    if (vi < controllers_.size()) {
        controllers_[vi].onEvent(event, kFixedDt);
    }
    if (event.type() == vne::events::EventType::eMouseMoved) {
        const auto& e = static_cast<const vne::events::MouseMovedEvent&>(event);
        last_x_ = e.x();
        last_y_ = e.y();
        first_mouse_ = false;
    }
}

vne::interaction::Inspect3DController* BaseInteractionLayer::getInspectController() {
    return controllers_.empty() ? nullptr : &controllers_[0];
}

vne::interaction::Inspect3DController* BaseInteractionLayer::getInspectController(int index) {
    if (index >= 0 && index < static_cast<int>(controllers_.size())) {
        return &controllers_[static_cast<size_t>(index)];
    }
    return getInspectController();
}

#endif  // VNE_TESTBED_INTERACTION
