#include "based/main.h"

#include "based/core/Handle.h"
#include "based/graphics/GraphicsPlatformImpl.h"
#include "based/graphics/Shader.h"
#include "based/graphics/Mesh.h"
#include "based/graphics/RenderManager.h"
#include "based/graphics/ShaderReflection.h"
#include "based/memory/ResourceManager.h"
#include "rfl/msgpack.hpp"

namespace based
{

    class Sandbox final : public App
    {
    public:
        void Initialize() override
        {
            BASED_INFO("=======================   INITIALIZING SANDBOX    =======================");

            PlatformGraphicsContext& GC = GetVulkanContext(Engine::Instance().GetRenderManager().GetGraphicsContext());
            GC.Initialize();
            
            MeshBuilder<> builder;
            builder.SetName("Test");
            builder.SetVertices({
                { .position = {  0.0f, -0.5f, 0.0f}, .normal = {0.0f, 0.0f, 0.0f}, .uv = {0.5f, 0.0f}},
                { .position = {  0.5f,  0.5f, 0.0f}, .normal = {0.0f, 0.0f, 0.0f}, .uv = {1.0f, 1.0f}},
                { .position = { -0.5f,  0.5f, 0.0f}, .normal = {0.0f, 0.0f, 0.0f}, .uv = {0.0f, 1.0f}},
            });
            builder.SetIndices({0, 1, 2});

            auto hMesh = Engine::Instance().GetResourceManager().CreateMesh(builder);
            
            auto hShader = Engine::Instance().GetResourceManager().LoadShader("/Engine/shaders/Test.bshdr");
            
            BASED_INFO("======================= DONE INITIALIZING SANDBOX =======================");
        }
        
        void Update(float fDeltaTime) override
        {
        }
        
        void Render() override
        {
        }
        
        void Shutdown() override
        {
            BASED_INFO("======================= SHUTTING DOWN SANDBOX =======================");
        }

        WindowProperties GetWindowProperties() override
        {
            WindowProperties props;
            props.title = "Sandbox";
            props.w = 1280;
            props.h = 720;

            return props;
        }
    };

    App* CreateApp()
    {
        return new Sandbox();
    }

    template<>
    const VertexInputLayout& GetVertexInputLayout<Vertex>()
    {
        static VertexInputLayout layout;
        if (layout.m_vVertexStreams.empty())
        {
            // TODO: We need to allow multiple input layouts for the same vertex type, depending on what
            // vertex buffers are currently bound. So this hardcoding needs to go.
            auto& stream = layout.m_vVertexStreams.emplace_back();
            stream.m_nBinding = 0;
            stream.m_stStride = sizeof(Vertex);
            stream.m_nInputRate = eVertexInputRate::kVertex;

            layout.m_vVertexAttributes = {
                VertexAttributeDescription{.m_stOffset = 0, .m_nLocation = 0, .m_nBinding = 0,
                    .m_nFormat = eVertexFormat::kR32G32B32_SFLOAT, .m_nSemantic = eVertexSemantic::kPosition,
                    .m_nSemanticIndex = 0},
                VertexAttributeDescription{.m_stOffset = offsetof(Vertex, normal), .m_nLocation = 1, .m_nBinding = 0,
                    .m_nFormat = eVertexFormat::kR32G32B32_SFLOAT, .m_nSemantic = eVertexSemantic::kNormal,
                    .m_nSemanticIndex = 0},
                VertexAttributeDescription{.m_stOffset = offsetof(Vertex, uv), .m_nLocation = 2, .m_nBinding = 0,
                    .m_nFormat = eVertexFormat::kR32G32_SFLOAT, .m_nSemantic = eVertexSemantic::kTexCoord,
                    .m_nSemanticIndex = 0},
            };
        }

        return layout;
    }
    
    // Don't actually need all that much memory for testing right now.
    const EngineMemoryPoolDescriptorList& GetMemoryPoolDescriptors()
    {
        static constexpr EngineMemoryPoolDescriptorList DefaultPoolDescriptors = {
            .pools = {{
                { 
                    ePoolIdentifier::kPersistentPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Persistent",
                        .m_stPoolSize = gib_to_bytes(3),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kPersistentPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kNone,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kNone,
                        .m_bIsGPUPool = false
                    }
                },
                { 
                    ePoolIdentifier::kPersistentGraphicsPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Persistent Graphics",
                        .m_stPoolSize = gib_to_bytes(1),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kPersistentGraphicsPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kCPUBARPreferred,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kBuffers,
                        .m_bIsGPUPool = true
                    }
                },
                { 
                    ePoolIdentifier::kPersistentDeviceGraphicsPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Persistent Device Graphics",
                        .m_stPoolSize = gib_to_bytes(1),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kPersistentDeviceGraphicsPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kGPUBARPreferred,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kNone,
                        .m_bIsGPUPool = true
                    }
                },
                { 
                    ePoolIdentifier::kTextureCPUPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Texture CPU",
                        .m_stPoolSize = mib_to_bytes(50),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kTextureCPUPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kPersistentPool),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kNone,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kNone,
                        .m_bIsGPUPool = false
                    }
                },
                { 
                    ePoolIdentifier::kTextureGPUPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Texture GPU",
                        .m_stPoolSize = gib_to_bytes(4),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kTextureGPUPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kGPUOnly,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kNone,
                        .m_bIsGPUPool = true
                    }
                },
                { 
                    ePoolIdentifier::kTextureSmallGPUPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Small Texture GPU",
                        .m_stPoolSize = mib_to_bytes(80),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kTextureSmallGPUPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kGPUOnly,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kNone,
                        .m_bIsGPUPool = true
                    }
                },
                { 
                    ePoolIdentifier::kScratchCPUPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Scratch CPU",
                        .m_stPoolSize = gib_to_bytes(1),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kScratchCPUPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kPersistentPool),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kNone,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kScratch,
                        .m_bIsGPUPool = false
                    }
                },
                { 
                    ePoolIdentifier::kScratchGPUPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Scratch GPU",
                        .m_stPoolSize = gib_to_bytes(3),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kScratchGPUPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kCPUBARPreferred,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kScratch | ePoolUsageIntent::kBuffers,
                        .m_bIsGPUPool = true
                    }
                },
                { 
                    ePoolIdentifier::kStagingPool, 
                    PoolDescriptor
                    {
                        .m_strPoolName = "Staging",
                        .m_stPoolSize = gib_to_bytes(1),
                        .m_ePoolID = to_underlying(ePoolIdentifier::kStagingPool),
                        .m_eParentPoolID = to_underlying(ePoolIdentifier::kInvalid),
                        .m_eGPUMemRequirements = eGPUMemoryRequirements::kCPUOnly,
                        .m_ePoolUsageIntent = ePoolUsageIntent::kScratch | ePoolUsageIntent::kBuffers,
                        .m_bIsGPUPool = true
                    }
                },
            }}
        };
        
        return DefaultPoolDescriptors;
    }
}
