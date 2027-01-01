/**
 * @file
 * @brief Implementation of the partial rendering of frames.
 */

#include "ui/rendering/frame_diff.hpp"
#include "ui/rendering/glass.hpp"

#include <GL/gl.h>
#include <backends/imgui_impl_opengl3.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace subdromos::ui {
namespace {
/** @brief Rectangle in interface coordinates, initially empty. */
struct Bounds {
    ImVec2 min{FLT_MAX, FLT_MAX}; ///< Top left corner.
    ImVec2 max{-FLT_MAX, -FLT_MAX}; ///< Bottom right corner.

    /**
     * @brief Extends the rectangle to include a point.
     * @param point Point to include.
     */
    void add(ImVec2 point) {
        min = ImVec2(std::min(min.x, point.x), std::min(min.y, point.y));
        max = ImVec2(std::max(max.x, point.x), std::max(max.y, point.y));
    }
    /**
     * @brief Removes what is outside of a clipping rectangle.
     * @param clip Left, top, right and bottom edges.
     */
    void limit(const std::array<float, 4> &clip) {
        min = ImVec2(std::max(min.x, clip[0]), std::max(min.y, clip[1]));
        max = ImVec2(std::min(max.x, clip[2]), std::min(max.y, clip[3]));
    }
    /**
     * @brief Converts the rectangle to pixels, including those that are partially covered.
     * @param scale Pixels per interface unit.
     * @param width Framebuffer width.
     * @param height Framebuffer height.
     * @return The region, limited to the framebuffer.
     */
    Region pixels(ImVec2 scale, int width, int height) const {
        if(min.x > max.x || min.y > max.y) return {};
        // Limited before the conversion, as clipping rectangles may be larger than an integer.
        const auto convert = [](float value, int limit) {
            return static_cast<int>(std::clamp(value, 0.0f, static_cast<float>(limit)));
        };
        return {convert(std::floor(min.x * scale.x) - 1.0f, width), convert(std::floor(min.y * scale.y) - 1.0f, height),
                convert(std::ceil(max.x * scale.x) + 1.0f, width), convert(std::ceil(max.y * scale.y) + 1.0f, height)};
    }
};

/**
 * @brief Converts the position of a panel to pixels.
 * @param placement Position.
 * @param margin Space added around the panel.
 * @param data Frame that contains the panel.
 * @return The region.
 */
Region panel_region(const Glass::Placement &placement, float margin, const ImDrawData &data) {
    const Region frame = frame_region(data);
    Bounds bounds;
    bounds.add(ImVec2(placement.min.x - margin, placement.min.y - margin));
    bounds.add(ImVec2(placement.max.x + margin, placement.max.y + margin));
    return bounds.pixels(data.FramebufferScale, frame.right, frame.bottom);
}

/**
 * @brief Tells whether two arrays have the same bytes.
 * @tparam T Trivially copyable type without unused bytes.
 * @param a First array.
 * @param b Second array.
 * @return true if they are identical.
 */
template<typename T>
bool same(const std::vector<T> &a, const std::vector<T> &b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}
}

void Region::add(const Region &other) {
    if(other.empty()) return;
    if(empty()) {
        *this = other;
        return;
    }
    left = std::min(left, other.left);
    top = std::min(top, other.top);
    right = std::max(right, other.right);
    bottom = std::max(bottom, other.bottom);
}

Region frame_region(const ImDrawData &data) {
    // Rounded in the same way as by the ImGui backend.
    return {0, 0, static_cast<int>(data.DisplaySize.x * data.FramebufferScale.x + 0.5f),
            static_cast<int>(data.DisplaySize.y * data.FramebufferScale.y + 0.5f)};
}

Region FrameDiff::compare(const List &before, const List &after, int width, int height) const {
    const ImVec2 scale(size_[2], size_[3]);
    Region changed;

    if(!same(before.indices, after.indices) || before.commands != after.commands ||
       before.vertices.size() != after.vertices.size()) {
        for(const List *list : {&before, &after}) {
            for(const Command &command : list->commands) {
                if(command.callback) continue;
                Bounds bounds;
                for(std::size_t i = 0; i < command.count; ++i) {
                    bounds.add(list->vertices[command.vertex_offset + list->indices[command.index_offset + i]].pos);
                }
                bounds.limit(command.clip);
                changed.add(bounds.pixels(scale, width, height));
            }
        }
        return changed;
    }
    if(same(before.vertices, after.vertices)) return changed;

    for(const Command &command : after.commands) {
        if(command.callback) continue;
        Bounds bounds;
        for(std::size_t i = command.index_offset; i + 2 < command.index_offset + std::size_t{command.count}; i += 3) {
            const std::size_t corners[] = {command.vertex_offset + std::size_t{after.indices[i]},
                                           command.vertex_offset + std::size_t{after.indices[i + 1]},
                                           command.vertex_offset + std::size_t{after.indices[i + 2]}};
            const bool differs = std::any_of(std::begin(corners), std::end(corners), [&](std::size_t corner) {
                return std::memcmp(&before.vertices[corner], &after.vertices[corner], sizeof(ImDrawVert)) != 0;
            });
            if(!differs) continue;
            for(const std::size_t corner : corners) {
                bounds.add(before.vertices[corner].pos);
                bounds.add(after.vertices[corner].pos);
            }
        }
        bounds.limit(command.clip);
        changed.add(bounds.pixels(scale, width, height));
    }
    return changed;
}

FrameChanges FrameDiff::update(const ImDrawData &data) {
    /** @brief Panel of liquid glass. */
    struct Panel {
        std::size_t list; ///< Window that contains it.
        Region area; ///< Its pixels.
        Region source; ///< Pixels on which its content depends.
    };
    /** @brief Pixels that differ. */
    struct Change {
        std::size_t list; ///< Window in which they are drawn.
        Region region; ///< Position.
    };
    std::vector<Panel> panels;
    const Region frame = frame_region(data);

    next_.resize(static_cast<std::size_t>(data.CmdLists.Size));
    for(std::size_t i = 0; i < next_.size(); ++i) {
        const ImDrawList &source = *data.CmdLists[static_cast<int>(i)];
        List &copy = next_[i];
        copy.vertices.assign(source.VtxBuffer.begin(), source.VtxBuffer.end());
        copy.indices.assign(source.IdxBuffer.begin(), source.IdxBuffer.end());
        copy.parameters.assign(source._CallbacksDataBuf.begin(), source._CallbacksDataBuf.end());
        copy.commands.clear();
        for(const ImDrawCmd &command : source.CmdBuffer) {
            const ImVec4 &clip = command.ClipRect;
            // Not ImDrawCmd::GetTexID(), which asserts on new textures: they are only uploaded by rendering.
            copy.commands.push_back({{clip.x, clip.y, clip.z, clip.w},
                                     command.UserCallback ? ImTextureID_Invalid : command.TexRef.GetTexID(),
                                     command.UserCallback,
                                     command.VtxOffset,
                                     command.IdxOffset,
                                     command.ElemCount});
            if(const auto placement = Glass::placement(command)) {
                panels.push_back(
                    {i, panel_region(*placement, 0.0f, data), panel_region(*placement, placement->margin, data)});
            }
        }
    }

    const std::array<float, 4> size = {data.DisplaySize.x, data.DisplaySize.y, data.FramebufferScale.x,
                                       data.FramebufferScale.y};
    bool complete = !known_ || size != size_ || next_.size() != lists_.size();
    known_ = true;
    size_ = size;

    std::vector<Change> changes;
    for(std::size_t i = 0; !complete && i < next_.size(); ++i) {
        complete = !same(lists_[i].parameters, next_[i].parameters);
        const Region region = compare(lists_[i], next_[i], frame.right, frame.bottom);
        if(!region.empty()) changes.push_back({i, region});
    }
    lists_.swap(next_);
    if(complete) return {{frame}, std::vector<bool>(panels.size(), true)};

    FrameChanges result;
    result.glass.resize(panels.size(), false);
    // The list grows, as a panel that changes may be behind another one.
    for(std::size_t i = 0; i < changes.size(); ++i) {
        const Change change = changes[i];
        result.regions.push_back(change.region);
        for(std::size_t j = 0; j < panels.size(); ++j) {
            const Panel &panel = panels[j];
            if(result.glass[j] || panel.list <= change.list || !panel.source.intersects(change.region)) continue;
            result.glass[j] = true;
            result.regions.push_back(panel.source);
            changes.push_back({panel.list, panel.area});
        }
    }

    // Overlapping regions are merged, which may make them reach another one.
    std::vector<Region> &regions = result.regions;
    for(bool stable = false; !stable;) {
        stable = true;
        for(std::size_t i = 0; i < regions.size(); ++i) {
            for(std::size_t j = regions.size() - 1; j > i; --j) {
                if(!regions[i].intersects(regions[j])) continue;
                regions[i].add(regions[j]);
                regions.erase(regions.begin() + static_cast<std::ptrdiff_t>(j));
                stable = false;
            }
        }
    }
    return result;
}

void render_region(ImDrawData &data, const Region &region, const std::vector<bool> &glass, const ImVec4 &background) {
    const Region frame = frame_region(data);
    glViewport(0, 0, frame.right, frame.bottom);
    glEnable(GL_SCISSOR_TEST);
    const std::array<int, 4> scissor = {region.left, frame.bottom - region.bottom, region.right - region.left,
                                        region.bottom - region.top};
    glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
    glClearColor(background.x, background.y, background.z, background.w);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);

    // The backend truncates the edges to whole pixels. The offset makes this insensitive to rounding errors.
    const ImVec2 scale = data.FramebufferScale;
    const ImVec4 limit(
        (static_cast<float>(region.left) + 0.25f) / scale.x, (static_cast<float>(region.top) + 0.25f) / scale.y,
        (static_cast<float>(region.right) + 0.25f) / scale.x, (static_cast<float>(region.bottom) + 0.25f) / scale.y);
    std::vector<ImDrawCmd> originals;
    std::size_t panel = 0;
    // Only the windows that have something in the region are sent to the GPU.
    ImDrawData visible_data = data;
    visible_data.CmdLists.clear();
    visible_data.TotalVtxCount = visible_data.TotalIdxCount = 0;
    for(ImDrawList *list : data.CmdLists) {
        bool visible = false;
        for(ImDrawCmd &command : list->CmdBuffer) {
            originals.push_back(command);
            if(const auto placement = Glass::placement(command)) {
                Glass::configure(command, static_cast<int>(panel), !glass[panel], scissor);
                ++panel;
                if(!region.intersects(panel_region(*placement, 0.0f, data))) {
                    command.UserCallback = nullptr;
                    command.ClipRect = ImVec4(0.0f, 0.0f, 0.0f, 0.0f); // Ignored by the backend
                } else {
                    visible = true;
                }
            } else if(!command.UserCallback) {
                ImVec4 &clip = command.ClipRect;
                clip = ImVec4(std::max(clip.x, limit.x), std::max(clip.y, limit.y), std::min(clip.z, limit.z),
                              std::min(clip.w, limit.w));
                visible = visible || (command.ElemCount > 0 && clip.x < clip.z && clip.y < clip.w);
            }
        }
        if(!visible) continue;
        visible_data.CmdLists.push_back(list);
        visible_data.TotalVtxCount += list->VtxBuffer.Size;
        visible_data.TotalIdxCount += list->IdxBuffer.Size;
    }
#ifndef IMGUI_DISABLE_OBSOLETE_FUNCTIONS
    visible_data.CmdListsCount = visible_data.CmdLists.Size;
#endif

    ImGui_ImplOpenGL3_RenderDrawData(&visible_data);

    std::size_t next = 0;
    for(ImDrawList *list : data.CmdLists) {
        for(ImDrawCmd &command : list->CmdBuffer) command = originals[next++];
    }
}
}
