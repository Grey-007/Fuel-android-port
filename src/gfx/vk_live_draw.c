#include "fuel_vk_live.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int32_t VkRes;
typedef uint32_t VkFlags;

typedef struct VkShaderModABI { uint32_t sType; const void *pNext; VkFlags flags; size_t codeSize; const uint32_t *pCode; } VkShaderModABI;
typedef struct VkDSLBindABI { uint32_t binding; uint32_t descriptorType; uint32_t descriptorCount; VkFlags stageFlags; const void *pImmutableSamplers; } VkDSLBindABI;
typedef struct VkDSLCreateABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t bindingCount; const VkDSLBindABI *pBindings; } VkDSLCreateABI;
typedef struct VkPipeLayoutABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t setLayoutCount; const uint64_t *pSetLayouts; uint32_t pushConstantRangeCount; const void *pPushConstantRanges; } VkPipeLayoutABI;
typedef struct VkDescPoolSzABI { uint32_t type; uint32_t descriptorCount; } VkDescPoolSzABI;
typedef struct VkDescPoolCreateABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t maxSets; uint32_t poolSizeCount; const VkDescPoolSzABI *pPoolSizes; } VkDescPoolCreateABI;
typedef struct VkDescSetAllocABI { uint32_t sType; const void *pNext; uint64_t descriptorPool; uint32_t descriptorSetCount; const uint64_t *pSetLayouts; } VkDescSetAllocABI;
typedef struct VkDescImgInfoABI { uint64_t sampler; uint64_t imageView; uint32_t imageLayout; } VkDescImgInfoABI;
typedef struct VkWriteDSABI { uint32_t sType; const void *pNext; uint64_t dstSet; uint32_t dstBinding; uint32_t dstArrayElement; uint32_t descriptorCount; uint32_t descriptorType; const VkDescImgInfoABI *pImageInfo; const void *pBufferInfo; const void *pTexelBufferView; } VkWriteDSABI;
typedef struct VkStageABI { uint32_t sType; const void *pNext; VkFlags flags; VkFlags stage; uint64_t module; const char *pName; const void *pSpecializationInfo; } VkStageABI;
typedef struct VkVtxBindABI { uint32_t binding; uint32_t stride; uint32_t inputRate; } VkVtxBindABI;
typedef struct VkVtxAttrABI { uint32_t location; uint32_t binding; uint32_t format; uint32_t offset; } VkVtxAttrABI;
typedef struct VkVtxInputABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t vertexBindingDescriptionCount; const VkVtxBindABI *pVertexBindingDescriptions; uint32_t vertexAttributeDescriptionCount; const VkVtxAttrABI *pVertexAttributeDescriptions; } VkVtxInputABI;
typedef struct VkInputAsmABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t topology; uint32_t primitiveRestartEnable; } VkInputAsmABI;
typedef struct VkViewportABI { float x, y, width, height, minDepth, maxDepth; } VkViewportABI;
typedef struct VkScissorABI { int32_t x, y; uint32_t w, h; } VkScissorABI;
typedef struct VkVpStateABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t viewportCount; const VkViewportABI *pViewports; uint32_t scissorCount; const VkScissorABI *pScissors; } VkVpStateABI;
typedef struct VkDynStateABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t dynamicStateCount; const uint32_t *pDynamicStates; } VkDynStateABI;
typedef struct VkRastABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t depthClampEnable; uint32_t rasterizerDiscardEnable; uint32_t polygonMode; VkFlags cullMode; uint32_t frontFace; uint32_t depthBiasEnable; float depthBiasConstantFactor; float depthBiasClamp; float depthBiasSlopeFactor; float lineWidth; } VkRastABI;
typedef struct VkMsaaABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t rasterizationSamples; uint32_t sampleShadingEnable; float minSampleShading; const uint32_t *pSampleMask; uint32_t alphaToCoverageEnable; uint32_t alphaToOneEnable; } VkMsaaABI;
typedef struct VkBlendAttABI { uint32_t blendEnable; uint32_t srcColorBlendFactor; uint32_t dstColorBlendFactor; uint32_t colorBlendOp; uint32_t srcAlphaBlendFactor; uint32_t dstAlphaBlendFactor; uint32_t alphaBlendOp; VkFlags colorWriteMask; } VkBlendAttABI;
typedef struct VkColorBlendABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t logicOpEnable; uint32_t logicOp; uint32_t attachmentCount; const VkBlendAttABI *pAttachments; float blendConstants[4]; } VkColorBlendABI;
typedef struct VkGfxPipeABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t stageCount; const VkStageABI *pStages; const VkVtxInputABI *pVertexInputState; const VkInputAsmABI *pInputAssemblyState; const void *pTessellationState; const VkVpStateABI *pViewportState; const VkRastABI *pRasterizationState; const VkMsaaABI *pMultisampleState; const void *pDepthStencilState; const VkColorBlendABI *pColorBlendState; const VkDynStateABI *pDynamicState; uint64_t layout; uint64_t renderPass; uint32_t subpass; uint64_t basePipelineHandle; int32_t basePipelineIndex; } VkGfxPipeABI;
typedef struct VkRPAttachABI { VkFlags flags; uint32_t format; uint32_t samples; uint32_t loadOp; uint32_t storeOp; uint32_t stencilLoadOp; uint32_t stencilStoreOp; uint32_t initialLayout; uint32_t finalLayout; } VkRPAttachABI;
typedef struct VkRPAttachRefABI { uint32_t attachment; uint32_t layout; } VkRPAttachRefABI;
typedef struct VkRPSubABI { VkFlags flags; uint32_t pipelineBindPoint; uint32_t inputCount; const VkRPAttachRefABI *pIn; uint32_t colorCount; const VkRPAttachRefABI *pCol; const VkRPAttachRefABI *pRes; const VkRPAttachRefABI *pDep; uint32_t presCount; const uint32_t *pPres; } VkRPSubABI;
typedef struct VkRPCreateABI { uint32_t sType; const void *pNext; VkFlags flags; uint32_t attCount; const VkRPAttachABI *pAtt; uint32_t subCount; const VkRPSubABI *pSub; uint32_t depCount; const void *pDep; } VkRPCreateABI;
typedef struct VkMemTypeABI { uint32_t propertyFlags; uint32_t heapIndex; } VkMemTypeABI;
typedef struct VkMemHeapABI { uint64_t size; uint32_t flags; uint32_t pad; } VkMemHeapABI;
typedef struct VkPhysMemPropsABI { uint32_t memoryTypeCount; VkMemTypeABI memoryTypes[32]; uint32_t memoryHeapCount; VkMemHeapABI memoryHeaps[16]; } VkPhysMemPropsABI;
typedef struct VkMemReqABI { uint64_t size; uint64_t alignment; uint32_t memoryTypeBits; } VkMemReqABI;
typedef struct VkMemAllocABI { uint32_t sType; const void *pNext; uint64_t allocationSize; uint32_t memoryTypeIndex; } VkMemAllocABI;
typedef struct VkBufCreateABI { uint32_t sType; const void *pNext; VkFlags flags; uint64_t size; VkFlags usage; uint32_t sharingMode; uint32_t queueFamilyIndexCount; const uint32_t *pQueueFamilyIndices; } VkBufCreateABI;

typedef VkRes (*PFN_CreateShader)(void *, const VkShaderModABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyShader)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateDSL)(void *, const VkDSLCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyDSL)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreatePL)(void *, const VkPipeLayoutABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyPL)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateDP)(void *, const VkDescPoolCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyDP)(void *, uint64_t, const void *);
typedef VkRes (*PFN_AllocDS)(void *, const VkDescSetAllocABI *, uint64_t *);
typedef void (*PFN_UpdateDS)(void *, uint32_t, const VkWriteDSABI *, uint32_t, const void *);
typedef VkRes (*PFN_CreateRP)(void *, const VkRPCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyRP)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateGP)(void *, uint64_t, uint32_t, const VkGfxPipeABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyGP)(void *, uint64_t, const void *);
typedef void (*PFN_GetMemProps)(void *, VkPhysMemPropsABI *);
typedef VkRes (*PFN_CreateBuf)(void *, const VkBufCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyBuf)(void *, uint64_t, const void *);
typedef void (*PFN_GetBufReq)(void *, uint64_t, VkMemReqABI *);
typedef VkRes (*PFN_BindBufMem)(void *, uint64_t, uint64_t, uint64_t);
typedef VkRes (*PFN_AllocMem)(void *, const VkMemAllocABI *, const void *, uint64_t *);
typedef void (*PFN_FreeMem)(void *, uint64_t, const void *);
typedef VkRes (*PFN_MapMem)(void *, uint64_t, uint64_t, uint64_t, VkFlags, void **);
typedef void (*PFN_UnmapMem)(void *, uint64_t);
typedef void (*PFN_CmdBindPipe)(void *, uint32_t, uint64_t);
typedef void (*PFN_CmdSetVp)(void *, uint32_t, uint32_t, const VkViewportABI *);
typedef void (*PFN_CmdSetSc)(void *, uint32_t, uint32_t, const VkScissorABI *);
typedef void (*PFN_CmdBindDS)(void *, uint32_t, uint64_t, uint32_t, uint32_t, const uint64_t *, uint32_t, const uint32_t *);
typedef void (*PFN_CmdBindVB)(void *, uint32_t, uint32_t, const uint64_t *, const uint64_t *);
typedef void (*PFN_CmdBindIB)(void *, uint64_t, uint64_t, uint32_t);
typedef void (*PFN_CmdDrawIdx)(void *, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);

static bool alloc_persistent_buf(
    FuelVkRenderer *vk,
    const VkPhysMemPropsABI *mp,
    size_t bytes,
    VkFlags usage,
    uint64_t *out_buf,
    uint64_t *out_mem,
    void **out_mapped
) {
    PFN_CreateBuf pfn_cb = NULL;
    PFN_DestroyBuf pfn_db = NULL;
    PFN_GetBufReq pfn_gbr = NULL;
    PFN_BindBufMem pfn_bbm = NULL;
    PFN_AllocMem pfn_am = NULL;
    PFN_FreeMem pfn_fm = NULL;
    PFN_MapMem pfn_mm = NULL;

    fuel_vk_get_dproc(vk, "vkCreateBuffer", &pfn_cb);
    fuel_vk_get_dproc(vk, "vkDestroyBuffer", &pfn_db);
    fuel_vk_get_dproc(vk, "vkGetBufferMemoryRequirements", &pfn_gbr);
    fuel_vk_get_dproc(vk, "vkBindBufferMemory", &pfn_bbm);
    fuel_vk_get_dproc(vk, "vkAllocateMemory", &pfn_am);
    fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);
    fuel_vk_get_dproc(vk, "vkMapMemory", &pfn_mm);

    if (!pfn_cb || !pfn_db || !pfn_gbr || !pfn_bbm || !pfn_am || !pfn_fm || !pfn_mm) {
        return false;
    }

    VkBufCreateABI bci = {12u, NULL, 0u, (uint64_t)bytes, usage, 0u, 0u, NULL};
    uint64_t buf = 0u, mem = 0u;
    if (pfn_cb(vk->device, &bci, NULL, &buf) != 0 || !buf) {
        return false;
    }
    VkMemReqABI req;
    pfn_gbr(vk->device, buf, &req);
    uint32_t mtype = 0u;
    bool found = false;
    for (uint32_t i = 0u; i < mp->memoryTypeCount && i < 32u; ++i) {
        if ((req.memoryTypeBits & (1u << i)) != 0u && (mp->memoryTypes[i].propertyFlags & 0x06u) == 0x06u) {
            mtype = i;
            found = true;
            break;
        }
    }
    if (!found) {
        pfn_db(vk->device, buf, NULL);
        return false;
    }
    VkMemAllocABI mai = {5u, NULL, req.size, mtype};
    void *ptr = NULL;
    if (pfn_am(vk->device, &mai, NULL, &mem) != 0
        || pfn_bbm(vk->device, buf, mem, 0u) != 0
        || pfn_mm(vk->device, mem, 0u, (uint64_t)bytes, 0u, &ptr) != 0
        || !ptr) {
        if (mem) pfn_fm(vk->device, mem, NULL);
        pfn_db(vk->device, buf, NULL);
        return false;
    }
    *out_buf = buf;
    *out_mem = mem;
    *out_mapped = ptr;
    return true;
}

bool fuel_vk_live_scene_init(FuelVkLiveScene *sc, FuelVkRenderer *vk) {
    if (!sc || !vk || !vk->stats.has_device || !vk->device || !vk->phys_device) {
        return false;
    }
    memset(sc, 0, sizeof(*sc));

    /* Pure white 4x4 RGBA8 texture so vertex colors render with exact fidelity */
    uint8_t white_4x4[64];
    memset(white_4x4, 0xFFu, sizeof(white_4x4));
    if (!fuel_vk_upload_rgba8_texture(vk, white_4x4, 4u, 4u, &sc->white_tex)) {
        return false;
    }

    PFN_CreateShader pfn_csm = NULL;
    PFN_CreateDSL pfn_cdsl = NULL;
    PFN_CreatePL pfn_cpl = NULL;
    PFN_CreateDP pfn_cdp = NULL;
    PFN_AllocDS pfn_ads = NULL;
    PFN_UpdateDS pfn_uds = NULL;
    PFN_CreateRP pfn_crp = NULL;
    PFN_CreateGP pfn_cgp = NULL;
    PFN_GetMemProps pfn_mp = NULL;

    fuel_vk_get_dproc(vk, "vkCreateShaderModule", &pfn_csm);
    fuel_vk_get_dproc(vk, "vkCreateDescriptorSetLayout", &pfn_cdsl);
    fuel_vk_get_dproc(vk, "vkCreatePipelineLayout", &pfn_cpl);
    fuel_vk_get_dproc(vk, "vkCreateDescriptorPool", &pfn_cdp);
    fuel_vk_get_dproc(vk, "vkAllocateDescriptorSets", &pfn_ads);
    fuel_vk_get_dproc(vk, "vkUpdateDescriptorSets", &pfn_uds);
    fuel_vk_get_dproc(vk, "vkCreateRenderPass", &pfn_crp);
    fuel_vk_get_dproc(vk, "vkCreateGraphicsPipelines", &pfn_cgp);
    fuel_vk_get_iproc(vk, "vkGetPhysicalDeviceMemoryProperties", &pfn_mp);

    if (!pfn_csm || !pfn_cdsl || !pfn_cpl || !pfn_cdp || !pfn_ads || !pfn_uds || !pfn_crp || !pfn_cgp || !pfn_mp) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }

    size_t vw = 0u, fw = 0u;
    const uint32_t *vc = fuel_spirv_get_2d_vert(&vw);
    const uint32_t *fc = fuel_spirv_get_2d_frag(&fw);
    VkShaderModABI vsmi = {16u, NULL, 0u, vw * 4u, vc};
    VkShaderModABI fsmi = {16u, NULL, 0u, fw * 4u, fc};
    if (pfn_csm(vk->device, &vsmi, NULL, &sc->vert_mod) != 0
        || pfn_csm(vk->device, &fsmi, NULL, &sc->frag_mod) != 0) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }

    VkDSLBindABI b0 = {0u, 1u, 1u, 0x10u, NULL}; /* COMBINED_IMAGE_SAMPLER, FRAGMENT */
    VkDSLCreateABI dslci = {32u, NULL, 0u, 1u, &b0};
    VkPipeLayoutABI plci = {30u, NULL, 0u, 1u, &sc->dsl, 0u, NULL};
    if (pfn_cdsl(vk->device, &dslci, NULL, &sc->dsl) != 0
        || pfn_cpl(vk->device, &plci, NULL, &sc->pipe_layout) != 0) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }

    VkDescPoolSzABI psz = {1u, 2u};
    VkDescPoolCreateABI dpci = {33u, NULL, 0u, 2u, 1u, &psz};
    VkDescSetAllocABI dsai = {34u, NULL, 0u, 1u, &sc->dsl};
    if (pfn_cdp(vk->device, &dpci, NULL, &sc->desc_pool) != 0) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }
    dsai.descriptorPool = sc->desc_pool;
    if (pfn_ads(vk->device, &dsai, &sc->desc_set) != 0
        || pfn_ads(vk->device, &dsai, &sc->lmenu_desc_set) != 0) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }
    VkDescImgInfoABI img_inf = {sc->white_tex.sampler, sc->white_tex.image_view, 5u}; /* SHADER_READ_ONLY_OPTIMAL */
    VkWriteDSABI wds[2] = {
        {35u, NULL, sc->desc_set, 0u, 0u, 1u, 1u, &img_inf, NULL, NULL},
        {35u, NULL, sc->lmenu_desc_set, 0u, 0u, 1u, 1u, &img_inf, NULL, NULL}
    };
    pfn_uds(vk->device, 2u, wds, 0u, NULL);

    if (vk->render_pass != 0u) {
        sc->render_pass = vk->render_pass;
        sc->owns_render_pass = false;
    } else {
        uint32_t fmt = vk->stats.vk_format != 0u ? vk->stats.vk_format : 37u;
        VkRPAttachABI att = {0u, fmt, 1u, 1u, 0u, 2u, 1u, 0u, 1000001002u};
        VkRPAttachRefABI cref = {0u, 2u};
        VkRPSubABI sub = {0u, 0u, 0u, NULL, 1u, &cref, NULL, NULL, 0u, NULL};
        VkRPCreateABI rpci = {38u, NULL, 0u, 1u, &att, 1u, &sub, 0u, NULL};
        if (pfn_crp(vk->device, &rpci, NULL, &sc->render_pass) != 0) {
            fuel_vk_live_scene_destroy(sc, vk);
            return false;
        }
        sc->owns_render_pass = true;
    }

    VkStageABI stages[2] = {
        {18u, NULL, 0u, 0x01u, sc->vert_mod, "main", NULL},
        {18u, NULL, 0u, 0x10u, sc->frag_mod, "main", NULL}
    };
    VkVtxBindABI vb = {0u, sizeof(FuelVkMenuVertex), 0u};
    VkVtxAttrABI va[3] = {
        {0u, 0u, 109u, 0u},
        {1u, 0u, 109u, 16u},
        {2u, 0u, 103u, 32u}
    };
    VkVtxInputABI vi = {19u, NULL, 0u, 1u, &vb, 3u, va};
    VkInputAsmABI ia = {20u, NULL, 0u, 3u, 0u}; /* TRIANGLE_LIST */
    uint32_t vp_w = vk->stats.extent_w > 0u ? vk->stats.extent_w : 1280u;
    uint32_t vp_h = vk->stats.extent_h > 0u ? vk->stats.extent_h : 720u;
    VkViewportABI vp = {0.0f, 0.0f, (float)vp_w, (float)vp_h, 0.0f, 1.0f};
    VkScissorABI scis = {0, 0, vp_w, vp_h};
    VkVpStateABI vps = {22u, NULL, 0u, 1u, &vp, 1u, &scis};
    const uint32_t dyn_states[2] = {0u, 1u}; /* VIEWPORT, SCISSOR */
    VkDynStateABI dyn = {27u, NULL, 0u, 2u, dyn_states};
    VkRastABI rs = {23u, NULL, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, 1.0f};
    VkMsaaABI ms = {24u, NULL, 0u, 1u, 0u, 1.0f, NULL, 0u, 0u};
    VkBlendAttABI ba = {1u, 6u, 7u, 0u, 1u, 0u, 0u, 0xFu};
    VkColorBlendABI cb = {26u, NULL, 0u, 0u, 0u, 1u, &ba, {0.0f, 0.0f, 0.0f, 0.0f}};
    VkGfxPipeABI gp = {
        28u, NULL, 0u, 2u, stages, &vi, &ia, NULL, &vps, &rs, &ms, NULL, &cb, &dyn,
        sc->pipe_layout, sc->render_pass, 0u, 0u, -1
    };

    if (pfn_cgp(vk->device, 0u, 1u, &gp, NULL, &sc->pipeline) != 0 || !sc->pipeline) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }

    VkPhysMemPropsABI mp;
    memset(&mp, 0, sizeof(mp));
    pfn_mp(vk->phys_device, &mp);
    if (!alloc_persistent_buf(
            vk, &mp, FUEL_VK_LIVE_MAX_VERTS * sizeof(FuelVkMenuVertex), 0x80u,
            &sc->vbuf, &sc->vmem, &sc->mapped_v)
        || !alloc_persistent_buf(
            vk, &mp, FUEL_VK_LIVE_MAX_INDICES * sizeof(uint16_t), 0x40u,
            &sc->ibuf, &sc->imem, &sc->mapped_i)) {
        fuel_vk_live_scene_destroy(sc, vk);
        return false;
    }

    sc->initialized = true;
    return true;
}

void fuel_vk_live_scene_destroy(FuelVkLiveScene *sc, FuelVkRenderer *vk) {
    if (!sc) {
        return;
    }
    if (sc->has_bike_mesh) {
        fuel_mesh_free_decoded(&sc->bike_mesh);
        sc->has_bike_mesh = false;
    }
    if (vk && vk->device) {
        PFN_DestroyBuf pfn_db = NULL;
        PFN_FreeMem pfn_fm = NULL;
        PFN_UnmapMem pfn_um = NULL;
        PFN_DestroyGP pfn_dgp = NULL;
        PFN_DestroyRP pfn_drp = NULL;
        PFN_DestroyDP pfn_ddp = NULL;
        PFN_DestroyPL pfn_dpl = NULL;
        PFN_DestroyDSL pfn_ddsl = NULL;
        PFN_DestroyShader pfn_dsm = NULL;

        fuel_vk_get_dproc(vk, "vkDestroyBuffer", &pfn_db);
        fuel_vk_get_dproc(vk, "vkFreeMemory", &pfn_fm);
        fuel_vk_get_dproc(vk, "vkUnmapMemory", &pfn_um);
        fuel_vk_get_dproc(vk, "vkDestroyPipeline", &pfn_dgp);
        fuel_vk_get_dproc(vk, "vkDestroyRenderPass", &pfn_drp);
        fuel_vk_get_dproc(vk, "vkDestroyDescriptorPool", &pfn_ddp);
        fuel_vk_get_dproc(vk, "vkDestroyPipelineLayout", &pfn_dpl);
        fuel_vk_get_dproc(vk, "vkDestroyDescriptorSetLayout", &pfn_ddsl);
        fuel_vk_get_dproc(vk, "vkDestroyShaderModule", &pfn_dsm);

        if (sc->mapped_v && sc->vmem && pfn_um) pfn_um(vk->device, sc->vmem);
        if (sc->mapped_i && sc->imem && pfn_um) pfn_um(vk->device, sc->imem);
        if (sc->vbuf && pfn_db) pfn_db(vk->device, sc->vbuf, NULL);
        if (sc->ibuf && pfn_db) pfn_db(vk->device, sc->ibuf, NULL);
        if (sc->vmem && pfn_fm) pfn_fm(vk->device, sc->vmem, NULL);
        if (sc->imem && pfn_fm) pfn_fm(vk->device, sc->imem, NULL);
        if (sc->pipeline && pfn_dgp) pfn_dgp(vk->device, sc->pipeline, NULL);
        if (sc->owns_render_pass && sc->render_pass && pfn_drp) pfn_drp(vk->device, sc->render_pass, NULL);
        if (sc->desc_pool && pfn_ddp) pfn_ddp(vk->device, sc->desc_pool, NULL);
        if (sc->pipe_layout && pfn_dpl) pfn_dpl(vk->device, sc->pipe_layout, NULL);
        if (sc->dsl && pfn_ddsl) pfn_ddsl(vk->device, sc->dsl, NULL);
        if (sc->vert_mod && pfn_dsm) pfn_dsm(vk->device, sc->vert_mod, NULL);
        if (sc->frag_mod && pfn_dsm) pfn_dsm(vk->device, sc->frag_mod, NULL);
        fuel_vk_destroy_texture(vk, &sc->lmenu_tex);
        fuel_vk_destroy_texture(vk, &sc->white_tex);
    }
    memset(sc, 0, sizeof(*sc));
}

static uint32_t read_le32_live(const uint8_t *p) {
    return (uint32_t)p[0]
        | ((uint32_t)p[1] << 8)
        | ((uint32_t)p[2] << 16)
        | ((uint32_t)p[3] << 24);
}

void fuel_vk_live_try_load_bike_mesh(FuelVkLiveScene *sc, const char *asset_root) {
    fuel_vk_live_try_load_assets(sc, NULL, asset_root);
}

void fuel_vk_live_try_load_assets(FuelVkLiveScene *sc, FuelVkRenderer *vk, const char *asset_root) {
    if (!sc || !asset_root || !*asset_root) {
        return;
    }
    if (!sc->has_bike_mesh) {
        char bike_path[1024];
        if (fuel_resolve_asset_path(asset_root, "DATAS\\BIKE.DPC", bike_path, sizeof(bike_path))) {
            FuelStreamingPoolHeader sp;
            uint32_t sec = 0u;
            if (fuel_dpc_open_streaming_pool(bike_path, &sp)
                && fuel_dpc_find_pool_sector_by_class(bike_path, &sp, 0x329ecce8u, sp.max_sector, &sec)) {
                FuelDpcObject mesh_obj;
                memset(&mesh_obj, 0, sizeof(mesh_obj));
                if (fuel_dpc_read_pool_object(bike_path, sec, 512u * 1024u, &mesh_obj)) {
                    sc->has_bike_mesh = fuel_mesh_decode_pool_vertices(&mesh_obj, 600u, &sc->bike_mesh);
                    fuel_dpc_free_object(&mesh_obj);
                }
            }
        }
    }
    if (!sc->has_menu_page) {
        char page_path[1024];
        if ((fuel_resolve_asset_path(asset_root, "GameTsc\\Interface\\TopMenu.tsc", page_path, sizeof(page_path))
                || fuel_resolve_asset_path(asset_root, "GameTsc\\Interface\\HubChallengesDescription.tsc", page_path, sizeof(page_path)))
            && fuel_menu_parse_tsc(page_path, &sc->menu_page)) {
            sc->has_menu_page = true;
        }
    }
    if (vk && vk->stats.has_device && vk->device && !sc->has_lmenu_tex && sc->lmenu_desc_set) {
        char lmenu_path[1024];
        FuelDpcBlockObjects objs;
        memset(&objs, 0, sizeof(objs));
        if (fuel_resolve_asset_path(asset_root, "DATAS\\LMENU.DPC", lmenu_path, sizeof(lmenu_path))
            && fuel_dpc_load_block0_objects(lmenu_path, &objs)) {
            const FuelDpcObject *best_tex = NULL;
            uint32_t best_area = 0u, best_w = 0u, best_h = 0u;
            for (size_t i = 0u; i < objs.count; ++i) {
                const FuelDpcObject *obj = &objs.items[i];
                if (obj->header.class_crc == 0x57b1f99eu && obj->link_size >= 18u
                    && obj->payload && obj->payload_size >= 2048u) {
                    uint32_t tw = read_le32_live(obj->link_data + 6u);
                    uint32_t th = read_le32_live(obj->link_data + 10u);
                    if (tw >= 64u && th >= 64u && tw <= 1024u && th <= 1024u && (tw * th) > best_area) {
                        best_area = tw * th;
                        best_w = tw;
                        best_h = th;
                        best_tex = obj;
                    }
                }
            }
            if (best_tex) {
                uint8_t *rgba = NULL;
                size_t rgba_bytes = 0u;
                if (fuel_gfx_decode_bc1_to_rgba8(best_tex->payload, best_tex->payload_size, best_w, best_h, &rgba, &rgba_bytes)) {
                    if (fuel_vk_upload_rgba8_texture(vk, rgba, best_w, best_h, &sc->lmenu_tex)) {
                        PFN_UpdateDS pfn_uds = NULL;
                        fuel_vk_get_dproc(vk, "vkUpdateDescriptorSets", &pfn_uds);
                        if (pfn_uds) {
                            VkDescImgInfoABI img_inf = {sc->lmenu_tex.sampler, sc->lmenu_tex.image_view, 5u};
                            VkWriteDSABI wds = {35u, NULL, sc->lmenu_desc_set, 0u, 0u, 1u, 1u, &img_inf, NULL, NULL};
                            pfn_uds(vk->device, 1u, &wds, 0u, NULL);
                            sc->has_lmenu_tex = true;
                        }
                    }
                    free(rgba);
                }
            }
            fuel_dpc_free_block_objects(&objs);
        }
    }
}

/* Note: ph_2d multiplies output by vec4(2.0, 2.0, 2.0, 1.0), so scale RGB by 0.5 for exact brightness */
static void push_quad_ndc(
    FuelVkLiveScene *sc,
    float x0, float y0, float x1, float y1,
    float r, float g, float b, float a
) {
    if (sc->staging_vcount + 4u > FUEL_VK_LIVE_MAX_VERTS
        || sc->staging_icount + 6u > FUEL_VK_LIVE_MAX_INDICES) {
        return;
    }
    uint16_t base = (uint16_t)sc->staging_vcount;
    const float cr = r * 0.5f, cg = g * 0.5f, cb = b * 0.5f;
    const float pts[4][2] = { {x0, y0}, {x1, y0}, {x1, y1}, {x0, y1} };
    for (int i = 0; i < 4; ++i) {
        FuelVkMenuVertex *v = &sc->staging_verts[sc->staging_vcount++];
        v->pos[0] = pts[i][0];
        v->pos[1] = pts[i][1];
        v->pos[2] = 0.0f;
        v->pos[3] = 1.0f;
        v->color[0] = cr;
        v->color[1] = cg;
        v->color[2] = cb;
        v->color[3] = a;
        v->uv[0] = 0.5f;
        v->uv[1] = 0.5f;
    }
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 1u);
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 3u);
}

static void push_screen_rect(
    FuelVkLiveScene *sc,
    uint32_t sw, uint32_t sh,
    const FuelTouchRectNdc *r,
    float red, float grn, float blu, float alp
) {
    if (!r || r->w <= 0 || r->h <= 0 || sw == 0u || sh == 0u) {
        return;
    }
    float x0 = (2.0f * (float)r->x / (float)sw) - 1.0f;
    float x1 = (2.0f * (float)(r->x + r->w) / (float)sw) - 1.0f;
    float y0 = (2.0f * (float)r->y / (float)sh) - 1.0f;
    float y1 = (2.0f * (float)(r->y + r->h) / (float)sh) - 1.0f;
    push_quad_ndc(sc, x0, y0, x1, y1, red, grn, blu, alp);
}

static void push_screen_outline(
    FuelVkLiveScene *sc,
    uint32_t sw, uint32_t sh,
    const FuelTouchRectNdc *r,
    int32_t thick,
    float red, float grn, float blu, float alp
) {
    if (!r || r->w <= thick * 2 || r->h <= thick * 2) {
        return;
    }
    FuelTouchRectNdc top = {r->x, r->y, r->w, thick};
    FuelTouchRectNdc bot = {r->x, r->y + r->h - thick, r->w, thick};
    FuelTouchRectNdc lft = {r->x, r->y + thick, thick, r->h - thick * 2};
    FuelTouchRectNdc rgt = {r->x + r->w - thick, r->y + thick, thick, r->h - thick * 2};
    push_screen_rect(sc, sw, sh, &top, red, grn, blu, alp);
    push_screen_rect(sc, sw, sh, &bot, red, grn, blu, alp);
    push_screen_rect(sc, sw, sh, &lft, red, grn, blu, alp);
    push_screen_rect(sc, sw, sh, &rgt, red, grn, blu, alp);
}

size_t fuel_vk_live_build_geometry(
    FuelVkLiveScene *sc,
    uint32_t screen_w,
    uint32_t screen_h,
    const FuelVehicleSimState *sim,
    const FuelInputState *input,
    bool show_touch_overlay,
    const FuelTouchRectNdc *steer_rect,
    const FuelTouchRectNdc *throttle_rect,
    const FuelTouchRectNdc *brake_rect,
    const FuelTouchRectNdc *handbrake_rect
) {
    if (!sc || screen_w == 0u || screen_h == 0u) {
        return 0u;
    }
    sc->staging_vcount = 0u;
    sc->staging_icount = 0u;

    /* 1. Deep Obsidian Engine Viewport Backdrop + Calibrated Ground Reference Grid */
    push_quad_ndc(sc, -1.0f, -1.0f, 1.0f, 1.0f, 0.03f, 0.04f, 0.06f, 1.0f);

    double pos_z = sim ? sim->z : 0.0;
    double head = sim ? sim->heading_rad : 0.0;
    float aspect = (screen_h > 0u) ? ((float)screen_w / (float)screen_h) : (16.0f / 10.0f);
    for (int g = -5; g <= 5; ++g) {
        float gx = (float)g * 0.16f;
        push_quad_ndc(sc, gx - 0.002f, -0.58f, gx + 0.002f, 0.62f, 0.09f, 0.13f, 0.18f, 0.55f);
        float gy = -0.45f + (float)(g + 5) * 0.10f;
        push_quad_ndc(sc, -0.82f, gy - 0.003f, 0.82f, gy + 0.003f, 0.09f, 0.13f, 0.18f, 0.55f);
    }

    /* 2. Real DATAS/BIKE.DPC (0x329ecce8) 3D Mesh Projection (Wireframe Triangles) */
    if (sc->has_bike_mesh && sc->bike_mesh.vertex_count >= 3u) {
        float yaw = (float)(head * 1.35 + pos_z * 0.03);
        float cy = cosf(yaw);
        float sy = sinf(yaw);
        float susp_y = sim ? (float)(sim->suspension_comp * 0.10) : 0.0f;
        float lean = input ? (input->steer * 0.18f) : 0.0f;
        float cl = cosf(lean);
        float sl = sinf(lean);

        size_t tri_stride = sc->bike_mesh.vertex_count > 360u ? 6u : 3u;
        for (size_t i = 0u; i + 2u < sc->bike_mesh.vertex_count && sc->staging_vcount + 16u < FUEL_VK_LIVE_MAX_VERTS; i += tri_stride) {
            float sx[3], sy_p[3];
            for (int k = 0; k < 3; ++k) {
                const FuelVkMenuVertex *mv = &sc->bike_mesh.vertices[i + (size_t)k];
                float lx = mv->pos[0] * cl - mv->pos[1] * sl;
                float ly = mv->pos[0] * sl + mv->pos[1] * cl;
                float lz = mv->pos[2];
                float wx = lx * cy - lz * sy;
                float wz = lx * sy + lz * cy + 2.35f;
                if (wz < 0.4f) wz = 0.4f;
                sx[k] = (wx * 1.65f) / (wz * (aspect > 0.1f ? aspect * 0.62f : 1.0f));
                sy_p[k] = ((-ly * 1.45f) + 0.15f + susp_y) / wz;
            }
            for (int e = 0; e < 3; ++e) {
                int n = (e + 1) % 3;
                float x0 = sx[e], y0 = sy_p[e], x1 = sx[n], y1 = sy_p[n];
                float dx = x1 - x0, dy = y1 - y0;
                float len = sqrtf(dx * dx + dy * dy);
                if (len < 0.0005f || len > 0.8f) continue;
                float nx = (-dy / len) * 0.0045f;
                float ny = (dx / len) * 0.0045f * aspect;
                if (sc->staging_vcount + 4u <= FUEL_VK_LIVE_MAX_VERTS && sc->staging_icount + 6u <= FUEL_VK_LIVE_MAX_INDICES) {
                    uint16_t base = (uint16_t)sc->staging_vcount;
                    const float pts[4][2] = {
                        {x0 - nx, y0 - ny}, {x1 - nx, y1 - ny},
                        {x1 + nx, y1 + ny}, {x0 + nx, y0 + ny}
                    };
                    for (int c = 0; c < 4; ++c) {
                        FuelVkMenuVertex *v = &sc->staging_verts[sc->staging_vcount++];
                        v->pos[0] = pts[c][0];
                        v->pos[1] = pts[c][1];
                        v->pos[2] = 0.0f;
                        v->pos[3] = 1.0f;
                        v->color[0] = 0.18f;
                        v->color[1] = 0.44f;
                        v->color[2] = 0.50f;
                        v->color[3] = 0.92f;
                        v->uv[0] = 0.5f;
                        v->uv[1] = 0.5f;
                    }
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 1u);
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
                    sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 3u);
                }
            }
        }
    }

    /* 3. Real GameTsc/Interface Menu Frame Cards */
    if (sc->has_menu_page && sc->menu_page.item_count > 0u) {
        FuelUiViewport mvp = fuel_compute_ui_viewport(screen_w, screen_h);
        size_t mv = 0u, mi = 0u;
        size_t rem_v = FUEL_VK_LIVE_MAX_VERTS - sc->staging_vcount;
        size_t rem_i = FUEL_VK_LIVE_MAX_INDICES - sc->staging_icount;
        if (rem_v >= 16u && rem_i >= 24u) {
            fuel_menu_build_gpu_quads(
                &sc->menu_page, NULL, &mvp, 0u,
                &sc->staging_verts[sc->staging_vcount], rem_v,
                &sc->staging_indices[sc->staging_icount], rem_i,
                &mv, &mi
            );
            for (size_t k = 0u; k < mv; ++k) {
                sc->staging_verts[sc->staging_vcount + k].color[0] *= 0.30f;
                sc->staging_verts[sc->staging_vcount + k].color[1] *= 0.30f;
                sc->staging_verts[sc->staging_vcount + k].color[2] *= 0.30f;
                sc->staging_verts[sc->staging_vcount + k].color[3] *= 0.55f;
            }
            for (size_t k = 0u; k < mi; ++k) {
                sc->staging_indices[sc->staging_icount + k] = (uint16_t)(sc->staging_indices[sc->staging_icount + k] + sc->staging_vcount);
            }
            sc->staging_vcount += mv;
            sc->staging_icount += mi;
        }
    }

    /* 4. Top-Center Speed / RPM Tachometer Cluster */
    float speed_n = sim ? (float)(sim->speed_mps / 45.0) : 0.0f;
    if (speed_n < 0.0f) speed_n = 0.0f;
    if (speed_n > 1.0f) speed_n = 1.0f;
    push_quad_ndc(sc, -0.26f, -0.94f, 0.26f, -0.85f, 0.05f, 0.07f, 0.11f, 0.80f);
    push_quad_ndc(sc, -0.24f, -0.92f, 0.24f, -0.87f, 0.12f, 0.15f, 0.20f, 0.85f);
    if (speed_n > 0.01f) {
        float bar_r = speed_n > 0.75f ? 0.96f : 0.20f;
        float bar_g = speed_n > 0.75f ? 0.45f : 0.85f;
        push_quad_ndc(sc, -0.24f, -0.92f, -0.24f + 0.48f * speed_n, -0.87f,
            bar_r, bar_g, 0.48f, 0.96f);
    }

    /* 5. Auto-Hiding Styled Touch Overlay Pads (Hidden whenever BT/USB Controller connected) */
    if (show_touch_overlay) {
        float st = input ? input->steer : 0.0f;
        float th = input ? input->throttle : 0.0f;
        float br = input ? input->brake : 0.0f;
        bool hb = input ? input->handbrake : false;

        /* Steering glass pad + crisp cyan border + sliding thumb indicator */
        push_screen_rect(sc, screen_w, screen_h, steer_rect, 0.08f, 0.16f, 0.26f, 0.46f);
        push_screen_outline(sc, screen_w, screen_h, steer_rect, 4, 0.30f, 0.70f, 0.98f, 0.80f);
        if (steer_rect && steer_rect->w > 0 && steer_rect->h > 0) {
            int32_t kx = steer_rect->x + (int32_t)((0.5f + 0.38f * st) * (float)steer_rect->w) - 20;
            int32_t ky = steer_rect->y + steer_rect->h / 2 - 20;
            FuelTouchRectNdc knob = {kx, ky, 40, 40};
            push_screen_rect(sc, screen_w, screen_h, &knob, 0.35f, 0.85f, 1.0f, 0.88f);
        }

        /* Throttle pedal (emerald) */
        push_screen_rect(sc, screen_w, screen_h, throttle_rect,
            0.08f, th > 0.1f ? 0.72f : 0.24f, 0.24f, th > 0.1f ? 0.72f : 0.48f);
        push_screen_outline(sc, screen_w, screen_h, throttle_rect, 4, 0.22f, 0.90f, 0.56f, 0.85f);

        /* Brake pedal (crimson) */
        push_screen_rect(sc, screen_w, screen_h, brake_rect,
            br > 0.1f ? 0.78f : 0.28f, 0.10f, 0.12f, br > 0.1f ? 0.72f : 0.48f);
        push_screen_outline(sc, screen_w, screen_h, brake_rect, 4, 0.96f, 0.36f, 0.36f, 0.85f);

        /* Handbrake pad (amber) */
        push_screen_rect(sc, screen_w, screen_h, handbrake_rect,
            hb ? 0.82f : 0.28f, hb ? 0.58f : 0.22f, 0.08f, hb ? 0.75f : 0.48f);
        push_screen_outline(sc, screen_w, screen_h, handbrake_rect, 4, 0.96f, 0.72f, 0.22f, 0.85f);
    }

    sc->solid_icount = (uint32_t)sc->staging_icount;
    sc->tex_icount = 0u;

    /* 6. Real Decoded DATAS/LMENU.DPC (0x57b1f99e) Texture Atlas Panel */
    if (sc->has_lmenu_tex
        && sc->staging_vcount + 4u <= FUEL_VK_LIVE_MAX_VERTS
        && sc->staging_icount + 6u <= FUEL_VK_LIVE_MAX_INDICES) {
        uint16_t base = (uint16_t)sc->staging_vcount;
        const float qpts[4][4] = {
            {-0.96f, -0.82f, 0.0f, 0.0f},
            {-0.62f, -0.82f, 1.0f, 0.0f},
            {-0.62f, -0.34f, 1.0f, 1.0f},
            {-0.96f, -0.34f, 0.0f, 1.0f}
        };
        for (int c = 0; c < 4; ++c) {
            FuelVkMenuVertex *v = &sc->staging_verts[sc->staging_vcount++];
            v->pos[0] = qpts[c][0];
            v->pos[1] = qpts[c][1];
            v->pos[2] = 0.0f;
            v->pos[3] = 1.0f;
            v->color[0] = 0.5f;
            v->color[1] = 0.5f;
            v->color[2] = 0.5f;
            v->color[3] = 0.96f;
            v->uv[0] = qpts[c][2];
            v->uv[1] = qpts[c][3];
        }
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 1u);
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 0u);
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 2u);
        sc->staging_indices[sc->staging_icount++] = (uint16_t)(base + 3u);
        sc->tex_icount = 6u;
    }

    if (sc->mapped_v && sc->mapped_i && sc->staging_vcount > 0u && sc->staging_icount > 0u) {
        memcpy(sc->mapped_v, sc->staging_verts, sc->staging_vcount * sizeof(FuelVkMenuVertex));
        memcpy(sc->mapped_i, sc->staging_indices, sc->staging_icount * sizeof(uint16_t));
    }
    sc->active_index_count = (uint32_t)sc->staging_icount;
    return sc->staging_icount / 6u;
}

typedef struct LiveRecordCtx {
    FuelVkLiveScene *sc;
    FuelVkRenderer *vk;
} LiveRecordCtx;

static void record_live_draw(
    void *cb,
    uint32_t extent_w,
    uint32_t extent_h,
    void *user_data
) {
    LiveRecordCtx *ctx = (LiveRecordCtx *)user_data;
    if (!ctx || !ctx->sc || !ctx->vk || !ctx->sc->initialized || ctx->sc->active_index_count == 0u) {
        return;
    }
    FuelVkLiveScene *sc = ctx->sc;
    FuelVkRenderer *vk = ctx->vk;

    PFN_CmdBindPipe pfn_bp = NULL;
    PFN_CmdSetVp pfn_vp = NULL;
    PFN_CmdSetSc pfn_sc = NULL;
    PFN_CmdBindDS pfn_bds = NULL;
    PFN_CmdBindVB pfn_bvb = NULL;
    PFN_CmdBindIB pfn_bib = NULL;
    PFN_CmdDrawIdx pfn_draw = NULL;

    fuel_vk_get_dproc(vk, "vkCmdBindPipeline", &pfn_bp);
    fuel_vk_get_dproc(vk, "vkCmdSetViewport", &pfn_vp);
    fuel_vk_get_dproc(vk, "vkCmdSetScissor", &pfn_sc);
    fuel_vk_get_dproc(vk, "vkCmdBindDescriptorSets", &pfn_bds);
    fuel_vk_get_dproc(vk, "vkCmdBindVertexBuffers", &pfn_bvb);
    fuel_vk_get_dproc(vk, "vkCmdBindIndexBuffer", &pfn_bib);
    fuel_vk_get_dproc(vk, "vkCmdDrawIndexed", &pfn_draw);

    if (!pfn_bp || !pfn_vp || !pfn_sc || !pfn_bds || !pfn_bvb || !pfn_bib || !pfn_draw) {
        return;
    }

    VkViewportABI vp = {0.0f, 0.0f, (float)extent_w, (float)extent_h, 0.0f, 1.0f};
    VkScissorABI scis = {0, 0, extent_w, extent_h};
    uint64_t zero_off = 0u;

    pfn_bp(cb, 0u, sc->pipeline);
    pfn_vp(cb, 0u, 1u, &vp);
    pfn_sc(cb, 0u, 1u, &scis);
    pfn_bvb(cb, 0u, 1u, &sc->vbuf, &zero_off);
    pfn_bib(cb, sc->ibuf, 0u, 0u);
    if (sc->solid_icount > 0u) {
        pfn_bds(cb, 0u, sc->pipe_layout, 0u, 1u, &sc->desc_set, 0u, NULL);
        pfn_draw(cb, sc->solid_icount, 1u, 0u, 0, 0u);
    }
    if (sc->has_lmenu_tex && sc->tex_icount > 0u && sc->lmenu_desc_set) {
        pfn_bds(cb, 0u, sc->pipe_layout, 0u, 1u, &sc->lmenu_desc_set, 0u, NULL);
        pfn_draw(cb, sc->tex_icount, 1u, sc->solid_icount, 0, 0u);
    }
}

bool fuel_vk_live_render_frame(
    FuelVkLiveScene *sc,
    FuelVkRenderer *vk
) {
    if (!sc || !vk || !sc->initialized) {
        return false;
    }
    LiveRecordCtx ctx = {sc, vk};
    return fuel_vk_renderer_draw_with_callback(
        vk, 0.06f, 0.09f, 0.16f, 1.0f, record_live_draw, &ctx);
}
