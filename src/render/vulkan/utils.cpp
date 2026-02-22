#include "utils.hpp"
#include "../Renderer.hpp"
#include "Vulkan.hpp"

// "UNASSIGNED-CoreValidation-Shader-OutputNotConsumed"
bool isIgnoredDebugMessage(const std::string& idName) {
    return false;
}

std::string resultToStr(VkResult res) {
    return std::to_string(res);
}

bool hasExtension(const std::vector<VkExtensionProperties>& extensions, const std::string& name) {
    return std::ranges::any_of(extensions, [name](const auto& ext) { return ext.extensionName == name; });
};

int findVkMemType(VkPhysicalDevice dev, VkMemoryPropertyFlags flags, uint32_t bits) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(dev, &props);

    for (unsigned i = 0; i < props.memoryTypeCount; ++i) {
        if (bits & (1 << i)) {
            if ((props.memoryTypes[i].propertyFlags & flags) == flags)
                return i;
        }
    }

    return -1;
}

bool isDisjoint(const Aquamarine::SDMABUFAttrs& attrs) {
    if (attrs.planes == 1) {
        return false;
    }

    struct stat fdStat;
    if (fstat(attrs.fds[0], &fdStat) != 0)
        return true;

    for (int i = 1; i < attrs.planes; i++) {
        struct stat fdStat2;
        if (fstat(attrs.fds[i], &fdStat2) != 0)
            return true;

        if (fdStat.st_ino != fdStat2.st_ino) {
            return true;
        }
    }

    return false;
}

void startRenderPassHelper(VkRenderPass renderPass, VkFramebuffer fb, const Vector2D& size, VkCommandBuffer cb) {
    VkRenderPassBeginInfo info = {
        .sType       = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass  = renderPass,
        .framebuffer = fb,
        .renderArea =
            {
                .extent = {size.x, size.y},
            },
        .clearValueCount = 0,
    };

    vkCmdBeginRenderPass(cb, &info, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport = {
        .width    = size.x,
        .height   = size.y,
        .maxDepth = 1,
    };
    vkCmdSetViewport(cb, 0, 1, &viewport);
}

SVkVertShaderData matToVertShader(const std::array<float, 9> mat) {
    return {
        .mat4 =
            {
                {mat[0], mat[1], 0, mat[2]},
                {mat[3], mat[4], 0, mat[5]},
                {0, 0, 1, 0},
                {0, 0, 0, 1},
            },
        .uvOffset = {0, 0},
        .uvSize   = {1, 1},
    };
}

void drawRegionRects(const CRegion& region, VkCommandBuffer cb) {
    if (!region.empty()) {
        const CBox max = {{0, 0}, {INT32_MAX, INT32_MAX}};
        region.forEachRect([&](const auto& RECT) {
            CBox       box = {RECT.x1, RECT.y1, RECT.x2 - RECT.x1, RECT.y2 - RECT.y1};
            const auto TR  = Math::wlTransformToHyprutils(Math::invertTransform(g_pHyprRenderer->m_renderData.pMonitor->m_transform));
            box.transform(TR, g_pHyprRenderer->m_renderData.pMonitor->m_transformedSize.x, g_pHyprRenderer->m_renderData.pMonitor->m_transformedSize.y);
            box           = box.intersection(max);
            VkRect2D rect = {
                .offset = {.x = box.x, .y = box.y},
                .extent = {.width = box.width, .height = box.height},
            };

            if (rect.offset.x < 0 || rect.offset.y < 0)
                Log::logger->log(Log::WARN, "vkCmdSetScissor tex {}x{}@{}x{}", rect.extent.width, rect.extent.height, rect.offset.x, rect.offset.y);

            vkCmdSetScissor(cb, 0, 1, &rect);
            vkCmdDraw(cb, 4, 1, 0, 0);
        });
    }
}
