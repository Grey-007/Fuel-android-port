#include "fuel_spirv.h"

#include <string.h>

/* Verified Adreno-safe SPIR-V 1.0 shader binaries emitted by _tools/hlsl_to_spv.py */
static const uint32_t kFuelSpv2dVert[] = {
    0x07230203u, 0x00010000u, 0x00000000u, 0x00000016u, 0x00000000u, 0x00020011u,
    0x00000001u, 0x0006000bu, 0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu,
    0x00000000u, 0x0003000eu, 0x00000000u, 0x00000001u, 0x000b000fu, 0x00000000u,
    0x00000002u, 0x6e69616du, 0x00000000u, 0x00000003u, 0x00000004u, 0x00000005u,
    0x00000006u, 0x00000007u, 0x00000008u, 0x00040047u, 0x00000006u, 0x0000000bu,
    0x00000000u, 0x00040047u, 0x00000003u, 0x0000001eu, 0x00000000u, 0x00040047u,
    0x00000004u, 0x0000001eu, 0x00000001u, 0x00040047u, 0x00000005u, 0x0000001eu,
    0x00000002u, 0x00040047u, 0x00000007u, 0x0000001eu, 0x00000000u, 0x00040047u,
    0x00000008u, 0x0000001eu, 0x00000001u, 0x00020013u, 0x00000009u, 0x00030021u,
    0x0000000au, 0x00000009u, 0x00030016u, 0x0000000bu, 0x00000020u, 0x00040017u,
    0x0000000cu, 0x0000000bu, 0x00000004u, 0x00040017u, 0x0000000du, 0x0000000bu,
    0x00000002u, 0x00040020u, 0x0000000eu, 0x00000001u, 0x0000000cu, 0x00040020u,
    0x0000000fu, 0x00000001u, 0x0000000du, 0x00040020u, 0x00000010u, 0x00000003u,
    0x0000000cu, 0x00040020u, 0x00000011u, 0x00000003u, 0x0000000du, 0x0004003bu,
    0x0000000eu, 0x00000003u, 0x00000001u, 0x0004003bu, 0x0000000eu, 0x00000004u,
    0x00000001u, 0x0004003bu, 0x0000000fu, 0x00000005u, 0x00000001u, 0x0004003bu,
    0x00000010u, 0x00000006u, 0x00000003u, 0x0004003bu, 0x00000010u, 0x00000007u,
    0x00000003u, 0x0004003bu, 0x00000011u, 0x00000008u, 0x00000003u, 0x00050036u,
    0x00000009u, 0x00000002u, 0x00000000u, 0x0000000au, 0x000200f8u, 0x00000012u,
    0x0004003du, 0x0000000cu, 0x00000013u, 0x00000003u, 0x0003003eu, 0x00000006u,
    0x00000013u, 0x0004003du, 0x0000000cu, 0x00000014u, 0x00000004u, 0x0003003eu,
    0x00000007u, 0x00000014u, 0x0004003du, 0x0000000du, 0x00000015u, 0x00000005u,
    0x0003003eu, 0x00000008u, 0x00000015u, 0x000100fdu, 0x00010038u,
};

static const uint32_t kFuelSpv2dFrag[] = {
    0x07230203u, 0x00010000u, 0x00000000u, 0x0000001cu, 0x00000000u, 0x00020011u,
    0x00000001u, 0x0006000bu, 0x00000001u, 0x4c534c47u, 0x6474732eu, 0x3035342eu,
    0x00000000u, 0x0003000eu, 0x00000000u, 0x00000001u, 0x0008000fu, 0x00000004u,
    0x00000002u, 0x6e69616du, 0x00000000u, 0x00000003u, 0x00000004u, 0x00000005u,
    0x00030010u, 0x00000002u, 0x00000007u, 0x00040047u, 0x00000003u, 0x0000001eu,
    0x00000000u, 0x00040047u, 0x00000004u, 0x0000001eu, 0x00000001u, 0x00040047u,
    0x00000005u, 0x0000001eu, 0x00000000u, 0x00040047u, 0x00000006u, 0x00000022u,
    0x00000000u, 0x00040047u, 0x00000006u, 0x00000021u, 0x00000000u, 0x00020013u,
    0x00000007u, 0x00030021u, 0x00000008u, 0x00000007u, 0x00030016u, 0x00000009u,
    0x00000020u, 0x00040017u, 0x0000000au, 0x00000009u, 0x00000004u, 0x00040017u,
    0x0000000bu, 0x00000009u, 0x00000002u, 0x00090019u, 0x0000000cu, 0x00000009u,
    0x00000001u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000001u, 0x00000000u,
    0x0003001bu, 0x0000000du, 0x0000000cu, 0x00040020u, 0x0000000eu, 0x00000001u,
    0x0000000au, 0x00040020u, 0x0000000fu, 0x00000001u, 0x0000000bu, 0x00040020u,
    0x00000010u, 0x00000003u, 0x0000000au, 0x00040020u, 0x00000011u, 0x00000000u,
    0x0000000du, 0x0004002bu, 0x00000009u, 0x00000012u, 0x40000000u, 0x0004002bu,
    0x00000009u, 0x00000013u, 0x3f800000u, 0x0007002cu, 0x0000000au, 0x00000014u,
    0x00000012u, 0x00000012u, 0x00000012u, 0x00000013u, 0x0004003bu, 0x0000000eu,
    0x00000003u, 0x00000001u, 0x0004003bu, 0x0000000fu, 0x00000004u, 0x00000001u,
    0x0004003bu, 0x00000010u, 0x00000005u, 0x00000003u, 0x0004003bu, 0x00000011u,
    0x00000006u, 0x00000000u, 0x00050036u, 0x00000007u, 0x00000002u, 0x00000000u,
    0x00000008u, 0x000200f8u, 0x00000015u, 0x0004003du, 0x0000000du, 0x00000016u,
    0x00000006u, 0x0004003du, 0x0000000bu, 0x00000017u, 0x00000004u, 0x00050057u,
    0x0000000au, 0x00000018u, 0x00000016u, 0x00000017u, 0x0004003du, 0x0000000au,
    0x00000019u, 0x00000003u, 0x00050085u, 0x0000000au, 0x0000001au, 0x00000019u,
    0x00000018u, 0x00050085u, 0x0000000au, 0x0000001bu, 0x0000001au, 0x00000014u,
    0x0003003eu, 0x00000005u, 0x0000001bu, 0x000100fdu, 0x00010038u,
};

bool fuel_spirv_validate_module(
    const uint32_t *words,
    size_t word_count,
    FuelSpirvCheck *out_check
) {
    if (!words || word_count < 5u || !out_check) {
        return false;
    }
    memset(out_check, 0, sizeof(*out_check));
    if (words[0] != 0x07230203u || words[3] == 0u || words[4] != 0u) {
        return false;
    }

    uint32_t ver_major = (words[1] >> 16) & 0xFFu;
    uint32_t ver_minor = (words[1] >> 8) & 0xFFu;
    size_t pos = 5u;
    while (pos < word_count) {
        uint32_t ins = words[pos];
        uint32_t wc = ins >> 16;
        if (wc == 0u || pos + (size_t)wc > word_count) {
            return false;
        }
        pos += (size_t)wc;
    }

    out_check->valid = (pos == word_count);
    out_check->version_major = ver_major;
    out_check->version_minor = ver_minor;
    out_check->adreno_v1_compat = (ver_major == 1u && ver_minor <= 3u);
    out_check->bound = words[3];
    out_check->word_count = word_count;
    return out_check->valid;
}

const uint32_t *fuel_spirv_get_2d_vert(size_t *out_word_count) {
    if (out_word_count) {
        *out_word_count = sizeof(kFuelSpv2dVert) / sizeof(kFuelSpv2dVert[0]);
    }
    return kFuelSpv2dVert;
}

const uint32_t *fuel_spirv_get_2d_frag(size_t *out_word_count) {
    if (out_word_count) {
        *out_word_count = sizeof(kFuelSpv2dFrag) / sizeof(kFuelSpv2dFrag[0]);
    }
    return kFuelSpv2dFrag;
}

/* Header-free Vulkan 1.0 Graphics Pipeline C-ABI structs */
typedef int32_t VkRes;
typedef uint32_t VkFlags;

typedef struct VkShaderModABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    size_t codeSize;
    const uint32_t *pCode;
} VkShaderModABI;

typedef struct VkDSLBindABI {
    uint32_t binding;
    uint32_t descriptorType;
    uint32_t descriptorCount;
    VkFlags stageFlags;
    const void *pImmutableSamplers;
} VkDSLBindABI;

typedef struct VkDSLCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t bindingCount;
    const VkDSLBindABI *pBindings;
} VkDSLCreateABI;

typedef struct VkPipeLayoutABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t setLayoutCount;
    const uint64_t *pSetLayouts;
    uint32_t pushConstantRangeCount;
    const void *pPushConstantRanges;
} VkPipeLayoutABI;

typedef struct VkStageABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    VkFlags stage;
    uint64_t module;
    const char *pName;
    const void *pSpecializationInfo;
} VkStageABI;

typedef struct VkVtxBindABI {
    uint32_t binding;
    uint32_t stride;
    uint32_t inputRate;
} VkVtxBindABI;

typedef struct VkVtxAttrABI {
    uint32_t location;
    uint32_t binding;
    uint32_t format;
    uint32_t offset;
} VkVtxAttrABI;

typedef struct VkVtxInputABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t vertexBindingDescriptionCount;
    const VkVtxBindABI *pVertexBindingDescriptions;
    uint32_t vertexAttributeDescriptionCount;
    const VkVtxAttrABI *pVertexAttributeDescriptions;
} VkVtxInputABI;

typedef struct VkInputAsmABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t topology;
    uint32_t primitiveRestartEnable;
} VkInputAsmABI;

typedef struct VkViewportABI {
    float x, y, width, height, minDepth, maxDepth;
} VkViewportABI;

typedef struct VkScissorABI {
    int32_t x, y;
    uint32_t w, h;
} VkScissorABI;

typedef struct VkVpStateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t viewportCount;
    const VkViewportABI *pViewports;
    uint32_t scissorCount;
    const VkScissorABI *pScissors;
} VkVpStateABI;

typedef struct VkRastABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t depthClampEnable;
    uint32_t rasterizerDiscardEnable;
    uint32_t polygonMode;
    VkFlags cullMode;
    uint32_t frontFace;
    uint32_t depthBiasEnable;
    float depthBiasConstantFactor;
    float depthBiasClamp;
    float depthBiasSlopeFactor;
    float lineWidth;
} VkRastABI;

typedef struct VkMsaaABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t rasterizationSamples;
    uint32_t sampleShadingEnable;
    float minSampleShading;
    const uint32_t *pSampleMask;
    uint32_t alphaToCoverageEnable;
    uint32_t alphaToOneEnable;
} VkMsaaABI;

typedef struct VkBlendAttABI {
    uint32_t blendEnable;
    uint32_t srcColorBlendFactor;
    uint32_t dstColorBlendFactor;
    uint32_t colorBlendOp;
    uint32_t srcAlphaBlendFactor;
    uint32_t dstAlphaBlendFactor;
    uint32_t alphaBlendOp;
    VkFlags colorWriteMask;
} VkBlendAttABI;

typedef struct VkColorBlendABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t logicOpEnable;
    uint32_t logicOp;
    uint32_t attachmentCount;
    const VkBlendAttABI *pAttachments;
    float blendConstants[4];
} VkColorBlendABI;

typedef struct VkGfxPipeABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t stageCount;
    const VkStageABI *pStages;
    const VkVtxInputABI *pVertexInputState;
    const VkInputAsmABI *pInputAssemblyState;
    const void *pTessellationState;
    const VkVpStateABI *pViewportState;
    const VkRastABI *pRasterizationState;
    const VkMsaaABI *pMultisampleState;
    const void *pDepthStencilState;
    const VkColorBlendABI *pColorBlendState;
    const void *pDynamicState;
    uint64_t layout;
    uint64_t renderPass;
    uint32_t subpass;
    uint64_t basePipelineHandle;
    int32_t basePipelineIndex;
} VkGfxPipeABI;

typedef struct VkRPAttachABI {
    VkFlags flags;
    uint32_t format;
    uint32_t samples;
    uint32_t loadOp;
    uint32_t storeOp;
    uint32_t stencilLoadOp;
    uint32_t stencilStoreOp;
    uint32_t initialLayout;
    uint32_t finalLayout;
} VkRPAttachABI;

typedef struct VkRPAttachRefABI {
    uint32_t attachment;
    uint32_t layout;
} VkRPAttachRefABI;

typedef struct VkRPSubABI {
    VkFlags flags;
    uint32_t pipelineBindPoint;
    uint32_t inputCount;
    const VkRPAttachRefABI *pIn;
    uint32_t colorCount;
    const VkRPAttachRefABI *pCol;
    const VkRPAttachRefABI *pRes;
    const VkRPAttachRefABI *pDep;
    uint32_t presCount;
    const uint32_t *pPres;
} VkRPSubABI;

typedef struct VkRPCreateABI {
    uint32_t sType;
    const void *pNext;
    VkFlags flags;
    uint32_t attCount;
    const VkRPAttachABI *pAtt;
    uint32_t subCount;
    const VkRPSubABI *pSub;
    uint32_t depCount;
    const void *pDep;
} VkRPCreateABI;

typedef VkRes (*PFN_CreateShader)(void *, const VkShaderModABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyShader)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateDSL)(void *, const VkDSLCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyDSL)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreatePL)(void *, const VkPipeLayoutABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyPL)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateRP2)(void *, const VkRPCreateABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyRP2)(void *, uint64_t, const void *);
typedef VkRes (*PFN_CreateGP)(void *, uint64_t, uint32_t, const VkGfxPipeABI *, const void *, uint64_t *);
typedef void (*PFN_DestroyGP)(void *, uint64_t, const void *);

bool fuel_vk_test_compile_2d_pipeline(
    FuelVkRenderer *vk,
    FuelVkPipelineReport *out_report
) {
    if (!out_report) {
        return false;
    }
    memset(out_report, 0, sizeof(*out_report));

    size_t vw = 0u, fw = 0u;
    const uint32_t *vcode = fuel_spirv_get_2d_vert(&vw);
    const uint32_t *fcode = fuel_spirv_get_2d_frag(&fw);
    out_report->vert_words = vw;
    out_report->frag_words = fw;

    if (!vk || !vk->stats.has_device || !vk->device) {
        return false;
    }
    out_report->device_available = true;

    PFN_CreateShader pfn_csm = NULL;
    PFN_DestroyShader pfn_dsm = NULL;
    PFN_CreateDSL pfn_cdsl = NULL;
    PFN_DestroyDSL pfn_ddsl = NULL;
    PFN_CreatePL pfn_cpl = NULL;
    PFN_DestroyPL pfn_dpl = NULL;
    PFN_CreateRP2 pfn_crp = NULL;
    PFN_DestroyRP2 pfn_drp = NULL;
    PFN_CreateGP pfn_cgp = NULL;
    PFN_DestroyGP pfn_dgp = NULL;

    fuel_vk_get_dproc(vk, "vkCreateShaderModule", &pfn_csm);
    fuel_vk_get_dproc(vk, "vkDestroyShaderModule", &pfn_dsm);
    fuel_vk_get_dproc(vk, "vkCreateDescriptorSetLayout", &pfn_cdsl);
    fuel_vk_get_dproc(vk, "vkDestroyDescriptorSetLayout", &pfn_ddsl);
    fuel_vk_get_dproc(vk, "vkCreatePipelineLayout", &pfn_cpl);
    fuel_vk_get_dproc(vk, "vkDestroyPipelineLayout", &pfn_dpl);
    fuel_vk_get_dproc(vk, "vkCreateRenderPass", &pfn_crp);
    fuel_vk_get_dproc(vk, "vkDestroyRenderPass", &pfn_drp);
    fuel_vk_get_dproc(vk, "vkCreateGraphicsPipelines", &pfn_cgp);
    fuel_vk_get_dproc(vk, "vkDestroyPipeline", &pfn_dgp);

    if (!pfn_csm || !pfn_dsm || !pfn_cdsl || !pfn_ddsl || !pfn_cpl
        || !pfn_dpl || !pfn_crp || !pfn_drp || !pfn_cgp || !pfn_dgp) {
        return false;
    }

    uint64_t vmod = 0u, fmod = 0u, dsl = 0u, pl = 0u, rp = 0u, pipe = 0u;
    VkShaderModABI vsmi = {16u, NULL, 0u, vw * 4u, vcode};
    VkShaderModABI fsmi = {16u, NULL, 0u, fw * 4u, fcode};
    VkRes r1 = pfn_csm(vk->device, &vsmi, NULL, &vmod);
    VkRes r2 = pfn_csm(vk->device, &fsmi, NULL, &fmod);
    if (r1 != 0 || r2 != 0 || !vmod || !fmod) {
        out_report->last_vk_result = r1 != 0 ? r1 : r2;
        if (vmod) pfn_dsm(vk->device, vmod, NULL);
        if (fmod) pfn_dsm(vk->device, fmod, NULL);
        return false;
    }
    out_report->shaders_created = true;

    VkDSLBindABI b0 = {0u, 1u, 1u, 0x10u, NULL}; /* binding 0: COMBINED_IMAGE_SAMPLER, FRAGMENT */
    VkDSLCreateABI dslci = {32u, NULL, 0u, 1u, &b0};
    VkPipeLayoutABI plci = {30u, NULL, 0u, 1u, &dsl, 0u, NULL};
    if (pfn_cdsl(vk->device, &dslci, NULL, &dsl) == 0
        && pfn_cpl(vk->device, &plci, NULL, &pl) == 0) {
        VkRPAttachABI att = {0u, 37u, 1u, 1u, 0u, 2u, 1u, 0u, 1000001002u};
        VkRPAttachRefABI cref = {0u, 2u};
        VkRPSubABI sub = {0u, 0u, 0u, NULL, 1u, &cref, NULL, NULL, 0u, NULL};
        VkRPCreateABI rpci = {38u, NULL, 0u, 1u, &att, 1u, &sub, 0u, NULL};
        if (pfn_crp(vk->device, &rpci, NULL, &rp) == 0) {
            VkStageABI stages[2] = {
                {18u, NULL, 0u, 0x01u, vmod, "main", NULL}, /* VERTEX_BIT */
                {18u, NULL, 0u, 0x10u, fmod, "main", NULL}  /* FRAGMENT_BIT */
            };
            VkVtxBindABI vb = {0u, 40u, 0u}; /* sizeof(vec4 + vec4 + vec2) = 40 */
            VkVtxAttrABI va[3] = {
                {0u, 0u, 109u, 0u},  /* R32G32B32A32_SFLOAT */
                {1u, 0u, 109u, 16u},
                {2u, 0u, 103u, 32u}  /* R32G32_SFLOAT */
            };
            VkVtxInputABI vi = {19u, NULL, 0u, 1u, &vb, 3u, va};
            VkInputAsmABI ia = {20u, NULL, 0u, 3u, 0u}; /* TRIANGLE_LIST */
            uint32_t vp_w = vk->stats.extent_w > 0u ? vk->stats.extent_w : 1280u;
            uint32_t vp_h = vk->stats.extent_h > 0u ? vk->stats.extent_h : 720u;
            VkViewportABI vp = {0.0f, 0.0f, (float)vp_w, (float)vp_h, 0.0f, 1.0f};
            VkScissorABI sc = {0, 0, vp_w, vp_h};
            VkVpStateABI vps = {22u, NULL, 0u, 1u, &vp, 1u, &sc};
            VkRastABI rs = {23u, NULL, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, 1.0f};
            VkMsaaABI ms = {24u, NULL, 0u, 1u, 0u, 1.0f, NULL, 0u, 0u};
            VkBlendAttABI ba = {1u, 6u, 7u, 0u, 1u, 0u, 0u, 0xFu}; /* src_alpha, 1-src_alpha */
            VkColorBlendABI cb = {26u, NULL, 0u, 0u, 0u, 1u, &ba, {0.0f, 0.0f, 0.0f, 0.0f}};
            VkGfxPipeABI gp = {28u, NULL, 0u, 2u, stages, &vi, &ia, NULL, &vps, &rs, &ms, NULL, &cb, NULL, pl, rp, 0u, 0u, -1};

            VkRes pres = pfn_cgp(vk->device, 0u, 1u, &gp, NULL, &pipe);
            out_report->last_vk_result = pres;
            out_report->pipeline_created = (pres == 0 && pipe != 0u);
        }
    }

    if (pipe) pfn_dgp(vk->device, pipe, NULL);
    if (rp) pfn_drp(vk->device, rp, NULL);
    if (pl) pfn_dpl(vk->device, pl, NULL);
    if (dsl) pfn_ddsl(vk->device, dsl, NULL);
    pfn_dsm(vk->device, vmod, NULL);
    pfn_dsm(vk->device, fmod, NULL);
    return out_report->pipeline_created;
}
