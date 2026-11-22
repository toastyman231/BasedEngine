#include <slang/slang.h>
#include <slang/slang-com-ptr.h>

using uint32 = uint32_t;

#define FLAG_IMPLEMENTATION
#include <tsoding/flag.h>

#include <rfl.hpp>
#include <rfl/msgpack.hpp>

#include <based/BasedDefines.h>
#include <based/graphics/ShaderReflection.h>

constexpr size_t kMaxReflectionDepth = 16;

void usage(FILE *stream)
{
    fprintf(stream, "Usage: ./BasedShaderTool [OPTIONS] [--] [ARGS]\n");
    fprintf(stream, "OPTIONS:\n");
    flag_print_options(stream);
}

SlangCompileTarget GetCompileTarget(const std::string& strTarget,
    std::optional<SlangCompileTarget> desktopOverride = std::nullopt)
{
    assert(!strTarget.empty() && "No target string given!");
    if (strTarget.empty()) return SlangCompileTarget::SLANG_TARGET_NONE;

    if (strTarget == "desktop" || strTarget == "legacy-desktop")
    {
        if (desktopOverride.has_value()) return desktopOverride.value();

        return SlangCompileTarget::SLANG_SPIRV;
    }

    if (strTarget == "web") return SlangCompileTarget::SLANG_WGSL;
    if (strTarget == "ios") return SlangCompileTarget::SLANG_METAL;
    if (strTarget == "android") return SlangCompileTarget::SLANG_SPIRV;

    assert(false && "Invalid target string given!");
    return SlangCompileTarget::SLANG_TARGET_NONE;
}

const char* SafeName(const char* pName)
{
    return pName ? pName : "";
}

// Slang reports unbounded sizes/counts as SLANG_UNBOUNDED_SIZE (~0), which won't fit in a uint32.
// We store those as 0.
uint32 ToUint32(size_t n)
{
    return n > std::numeric_limits<uint32>::max() ? 0u : static_cast<uint32>(n);
}

slang::ParameterCategory GetPrimaryCategory(slang::TypeLayoutReflection& type)
{
    return type.getCategoryCount() > 0 ? type.getCategoryByIndex(0) : type.getParameterCategory();
}

bool ReflectType(based::ShaderUniformType& uniform, slang::TypeLayoutReflection& type, std::vector<std::string>& vReflectedPointers);

bool ReflectField(based::ShaderUniformType& uniform, slang::VariableLayoutReflection& field, std::vector<std::string>& vReflectedPointers)
{
    uniform.m_strName = SafeName(field.getName());

    slang::TypeLayoutReflection* pTypeLayout = field.getTypeLayout();
    assert(pTypeLayout && "Invalid type layout!");
    if (!pTypeLayout) return false;
    
    if (!ReflectType(uniform, *pTypeLayout, vReflectedPointers))
        return false;

    // Offset is on the variable layout, in whatever category the field occupies
    if (field.getCategoryCount() > 0)
    {
        uniform.m_nOffset = ToUint32(field.getOffset(field.getCategoryByIndex(0)));
    }

    return true;
}

// bExpandPointers: true only for the first pointer reached. Pointers inside an expanded pointee record
// just the pointee's name, so self-referencing types (Node* next) can't recurse forever.
bool ReflectType(based::ShaderUniformType& uniform, slang::TypeLayoutReflection& type, std::vector<std::string>& vReflectedPointers)
{
    if (vReflectedPointers.size() >= kMaxReflectionDepth)
    {
        fprintf(stderr, "Error! Reflection depth limit reached (type: %s)\n", SafeName(type.getName()));
        return false;
    }

    uniform.m_strTypeName = SafeName(type.getName());

    const slang::ParameterCategory eCategory = GetPrimaryCategory(type);
    const auto eSlangCategory = static_cast<SlangParameterCategory>(eCategory);

    uniform.m_nSize = ToUint32(type.getSize(eSlangCategory));
    uniform.m_nAlignment = static_cast<uint32>(type.getAlignment(eSlangCategory));

    bool bResult = true;

    switch (type.getKind())
    {
    default:
    case slang::TypeReflection::Kind::None:
        fprintf(stderr, "Error! TypeKind was None or unhandled! (type: %s)\n", uniform.m_strTypeName.c_str());
        return false;
    case slang::TypeReflection::Kind::Scalar:
        uniform.m_nKind = based::eUniformValueKind::kScalar;
        break;
    case slang::TypeReflection::Kind::Vector:
        uniform.m_nKind = based::eUniformValueKind::kVector;
        break;
    case slang::TypeReflection::Kind::Matrix:
        uniform.m_nKind = based::eUniformValueKind::kMatrix;
        break;
    case slang::TypeReflection::Kind::Struct:
    {
        uniform.m_nKind = based::eUniformValueKind::kStruct;
            
        vReflectedPointers.emplace_back(uniform.m_strTypeName);
            
        const uint32 nNumFields = type.getFieldCount();
        uniform.m_vFields.resize(nNumFields);
        for (uint32 i = 0; i < nNumFields; ++i)
        {
            slang::VariableLayoutReflection* pVarLayout = type.getFieldByIndex(i);
            assert(pVarLayout && "Invalid variable layout!");
            if (!pVarLayout)
            {
                bResult = false;
                break;
            }
            
            bResult &= ReflectField(uniform.m_vFields[i], *pVarLayout, vReflectedPointers);
        }
        break;
    }
    case slang::TypeReflection::Kind::Array:
    {
        uniform.m_nKind = based::eUniformValueKind::kArray;
        uniform.m_nElementCount = ToUint32(type.getElementCount());
        uniform.m_nElementStride = ToUint32(type.getElementStride(eSlangCategory));

        // Convention: the element type is m_vFields[0]
        uniform.m_vFields.resize(1);
        slang::TypeLayoutReflection* pTypeLayout = type.getElementTypeLayout();
        assert(pTypeLayout && "Invalid type layout!");
        if (!pTypeLayout)
        {
            bResult = false;
            break;
        }
            
        bResult &= ReflectType(uniform.m_vFields[0], *pTypeLayout, vReflectedPointers);
        break;
    }

    case slang::TypeReflection::Kind::ParameterBlock: // Don't need to distinguish right now
    case slang::TypeReflection::Kind::ConstantBuffer:
    {
        uniform.m_nKind = based::eUniformValueKind::kConstantBuffer;

        slang::TypeLayoutReflection* pElemType = type.getElementTypeLayout();
        if (!pElemType)
        {
            bResult = false;
            break;
        }

        uniform.m_vFields.resize(1);
        bResult &= ReflectType(uniform.m_vFields[0], *pElemType, vReflectedPointers);

        // The wrapper's own size/alignment are in binding-slot units, so describe the contents instead
        uniform.m_nSize = uniform.m_vFields[0].m_nSize;
        uniform.m_nAlignment = uniform.m_vFields[0].m_nAlignment;
        break;
    }

    case slang::TypeReflection::Kind::Pointer:
    {
        uniform.m_nKind = based::eUniformValueKind::kPointer;

        slang::TypeLayoutReflection* pPointee = type.getElementTypeLayout();
        if (!pPointee)
        {
            bResult = false;
            break;
        }

        const std::string strPointeeName = SafeName(pPointee->getName());
        const bool bCycle = !strPointeeName.empty() &&
            std::ranges::find(vReflectedPointers, strPointeeName) != vReflectedPointers.end();

        uniform.m_vFields.resize(1);
        if (bCycle)
        {
            // Already being expanded further up this path: record identity only.
            uniform.m_vFields[0].m_strTypeName = strPointeeName;
            if (pPointee->getKind() == slang::TypeReflection::Kind::Struct)
                uniform.m_vFields[0].m_nKind = based::eUniformValueKind::kStruct;
        }
        else
        {
            bResult &= ReflectType(uniform.m_vFields[0], *pPointee, vReflectedPointers);
        }
        break;
    }
    case slang::TypeReflection::Kind::SamplerState:
        uniform.m_nKind = based::eUniformValueKind::kSampler;
        uniform.m_nSize = 0;       // opaque: no uniform bytes
        uniform.m_nAlignment = 0;
        break;

    case slang::TypeReflection::Kind::Resource:
    {
        uniform.m_nKind = based::eUniformValueKind::kResource;
        uniform.m_nSize = 0;
        uniform.m_nAlignment = 0;

        const SlangResourceShape shape = type.getResourceShape();
        uniform.m_nResourceShape = shape & SLANG_RESOURCE_BASE_SHAPE_MASK;
        uniform.m_bResourceArray = (shape & SLANG_TEXTURE_ARRAY_FLAG) != 0;
        uniform.m_nResourceAccess = static_cast<uint32>(type.getResourceAccess());

        break;
    }
    }

    return bResult;
}

int main(int argc, char* argv[])
{
    char** strInput = flag_str("i", "", "Path to the shader source to compile and generate reflection info");
    char** strOutput = flag_str("o", "", "Location to write shader binary to. Must be .bshdr!");
    char** strCache = flag_str("cache", "",
        "Path to cache compiled modules at. If no path is given, modules will not be cached.");
    char** strConfig = flag_str("c", "DevelopmentEditor",
        "Config to compile for. OPTIONS: Debug[Editor|Game], Development[Editor|Game], Release[Editor|Game]");
    char** strTarget = flag_str("t", "desktop",
        "Target platform to compile for. OPTIONS: desktop, legacy-desktop, web, ios, android");
    Flag_List* lDefines = flag_list("define", "List of defines to pass to the compiler");
    Flag_List_Mut* lSearchPaths = flag_list_mut("search", "List of paths to search for included files or imported modules.");

    if (!flag_parse(argc, argv))
    {
        usage(stderr);
        flag_print_error(stderr);
        exit(1);
    }

    if (strcmp(*strInput, "") == 0)
    {
        fprintf(stderr, "Error: Invalid input - %s!\n", *strInput ? *strInput : "<NONE>");
        exit(1);
    }

    if (strcmp(*strOutput, "") != 0 && std::filesystem::path(*strOutput).extension().string().find("bshdr") == std::string::npos)
    {
        fprintf(stderr, "Error: Invalid output - %s!\n", *strOutput ? *strOutput : "<NONE>");
        exit(1);
    }

    if (strcmp(*strCache, "") != 0)
    {
        flag_list_append(char*, lSearchPaths, *strCache);
    }

    std::filesystem::path inPath(*strInput);

    argc = flag_rest_argc();
    argv = flag_rest_argv();
    
    Slang::ComPtr<slang::IGlobalSession> pGlobalSession;
    slang::createGlobalSession(pGlobalSession.writeRef());

    slang::TargetDesc targetDesc{};
    targetDesc.format = GetCompileTarget(*strTarget);

    assert(targetDesc.format != SlangCompileTarget::SLANG_TARGET_NONE
        && targetDesc.format != SlangCompileTarget::SLANG_TARGET_UNKNOWN
        && "Invalid target format returned!");
    if (targetDesc.format == SlangCompileTarget::SLANG_TARGET_NONE
        || targetDesc.format == SlangCompileTarget::SLANG_TARGET_UNKNOWN)
    {
        fprintf(stderr, "Error: invalid target format returned!\n");
        exit(1);
    }

    std::vector<slang::CompilerOptionEntry> options;
    switch (targetDesc.format)
    {
    case SLANG_SPIRV:
        {
            auto& option = options.emplace_back();
            option = {slang::CompilerOptionName::EmitSpirvDirectly, {slang::CompilerOptionValueKind::Int, 1}};
            option = options.emplace_back();
            option = {slang::CompilerOptionName::VulkanUseEntryPointName, {slang::CompilerOptionValueKind::Int, 1}};
        }
        break;
    case SLANG_DXIL:
    case SLANG_METAL:
    case SLANG_WGSL:
    default:
        assert(false && "Not implemented yet!");
        exit(1);
    }

    for (size_t i = 0; i < lDefines->count; ++i)
    {
        auto& option = options.emplace_back();
        option = {slang::CompilerOptionName::MacroDefine,
            {slang::CompilerOptionValueKind::String, 0, 0, lDefines->items[i]}};
        if (targetDesc.format == SLANG_SPIRV
            && std::string(lDefines->items[i]).find("BASED_USE_BUFFER_DEVICE_ADDRESS") != std::string::npos)
        {
            option = options.emplace_back();
            option = {slang::CompilerOptionName::GLSLForceScalarLayout, {slang::CompilerOptionValueKind::Int, 1}};
        }
    }

    slang::SessionDesc sessionDesc{};
    sessionDesc.targets = &targetDesc;
    sessionDesc.targetCount = 1;
    sessionDesc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;
    sessionDesc.compilerOptionEntries = options.data();
    sessionDesc.compilerOptionEntryCount = static_cast<uint32>(options.size());
    if (lSearchPaths->count > 0)
    {
        sessionDesc.searchPaths = lSearchPaths->items;
        sessionDesc.searchPathCount = lSearchPaths->count;
    }

    Slang::ComPtr<slang::ISession> pSlangSession;
    pGlobalSession->createSession(sessionDesc, pSlangSession.writeRef());

    Slang::ComPtr<slang::IBlob> pOutDiagnostics;

    Slang::ComPtr<slang::IModule> pModule{
        pSlangSession->loadModuleFromSource(
            inPath.stem().string().c_str(), inPath.string().c_str(), nullptr, pOutDiagnostics.writeRef())
    };

    if (pOutDiagnostics || !pModule)
    {
        const char* pMessage = static_cast<const char*>(pOutDiagnostics->getBufferPointer());
        fprintf(stderr, "Error: %s\n", pMessage);
        exit(1);
    }

    if (strcmp(*strCache, "") != 0 && pModule->getDefinedEntryPointCount() <= 0)
    {
        std::filesystem::path outPath(*strOutput);
        std::filesystem::path cachePath(*strCache);
        cachePath /= outPath.filename();
        cachePath.replace_extension(".slang-module");
        if (!exists(cachePath.parent_path()))
        {
            std::filesystem::create_directories(cachePath.parent_path());
        }
        
        if (SLANG_FAILED(pModule->writeToFile(cachePath.string().c_str())))
        {
            fprintf(stderr, "Error writing module to %s! Check that your path is correct.\n", cachePath.string().c_str());
            exit(1);
        }
        return 0;
    }
    if (strcmp(*strCache, "") == 0 && pModule->getDefinedEntryPointCount() <= 0)
    {
        fprintf(stderr, "Error: No cache path was provided, but input has no entry points! This will not compile.\n");
        exit(1);
    }

    std::vector<Slang::ComPtr<slang::IEntryPoint>> entryPoints;
    std::vector<slang::IComponentType*> components;
    components.push_back(pModule);

    for (SlangInt32 i = 0; i < pModule->getDefinedEntryPointCount(); ++i)
    {
        Slang::ComPtr<slang::IEntryPoint> ep;
        pModule->getDefinedEntryPoint(i, ep.writeRef());
        entryPoints.emplace_back(ep);
        components.emplace_back(ep);
    }

    
    Slang::ComPtr<slang::IComponentType> pComposite;
    pSlangSession->createCompositeComponentType(
        components.data(), static_cast<SlangInt>(components.size()),
        pComposite.writeRef(), pOutDiagnostics.writeRef());
    if (pOutDiagnostics || !pComposite)
    {
        const char* pMessage = static_cast<const char*>(pOutDiagnostics->getBufferPointer());
        fprintf(stderr, "Error: %s\n", pMessage);
        exit(1);
    }
    
    Slang::ComPtr<slang::IComponentType> pLinkedModule;
    SlangResult result = pComposite->link(pLinkedModule.writeRef(), pOutDiagnostics.writeRef());

    if (SLANG_FAILED(result) ||!pLinkedModule)
    {
        const char* pMessage = static_cast<const char*>(pOutDiagnostics->getBufferPointer());
        fprintf(stderr, "Error: %s\n", pMessage);
        exit(1);
    }

    Slang::ComPtr<ISlangBlob> pCode;
    result = pLinkedModule->getTargetCode(0, pCode.writeRef(), pOutDiagnostics.writeRef());

    if (SLANG_FAILED(result) ||!pCode)
    {
        const char* pMessage = static_cast<const char*>(pOutDiagnostics->getBufferPointer());
        fprintf(stderr, "Error: %s\n", pMessage);
        exit(1);
    }

    const auto* pRawData = static_cast<const std::byte*>(pCode->getBufferPointer());
    const size_t stByteSize = pCode->getBufferSize();

    const std::vector<std::byte> vData(pRawData, pRawData + stByteSize);

    based::ShaderFile shaderFile;
    shaderFile.m_Bytecode = vData;

    based::ShaderReflection& reflection = shaderFile.m_Reflection;
    slang::ProgramLayout* pLayout = pLinkedModule->getLayout(0);

    uint64 nNumEntryPoints = pLayout->getEntryPointCount();
    reflection.m_vEntryPoints.resize(nNumEntryPoints);
    
    for (uint64 i = 0; i < nNumEntryPoints; ++i)
    {
        slang::EntryPointLayout* pEntry = pLayout->getEntryPointByIndex(i);
        based::ShaderEntryPoint& entry = reflection.m_vEntryPoints[i];
        entry.m_strName = pEntry->getName();
        switch (pEntry->getStage())
        {
        default:
        case SLANG_STAGE_DISPATCH:
        case SLANG_STAGE_NONE:
            entry.m_nStage = based::eShaderStage::kNone;
            break;
        case SLANG_STAGE_FRAGMENT:
            entry.m_nStage = based::eShaderStage::kFragment;
            break;
        case SLANG_STAGE_VERTEX:
            entry.m_nStage = based::eShaderStage::kVertex;
            break;
        case SLANG_STAGE_HULL:
            entry.m_nStage = based::eShaderStage::kTessellationControl;
            break;
        case SLANG_STAGE_DOMAIN:
            entry.m_nStage = based::eShaderStage::kTessellationEvaluation;
            break;
        case SLANG_STAGE_GEOMETRY:
            entry.m_nStage = based::eShaderStage::kGeometry;
            break;
        case SLANG_STAGE_COMPUTE:
            entry.m_nStage = based::eShaderStage::kCompute;
            break;
        case SLANG_STAGE_RAY_GENERATION:
            entry.m_nStage = based::eShaderStage::kRayGen;
            break;
        case SLANG_STAGE_INTERSECTION:
            entry.m_nStage = based::eShaderStage::kIntersection;
            break;
        case SLANG_STAGE_ANY_HIT:
            entry.m_nStage = based::eShaderStage::kAnyHit;
            break;
        case SLANG_STAGE_CLOSEST_HIT:
            entry.m_nStage = based::eShaderStage::kClosestHit;
            break;
        case SLANG_STAGE_MISS:
            entry.m_nStage = based::eShaderStage::kMiss;
            break;
        case SLANG_STAGE_CALLABLE:
            entry.m_nStage = based::eShaderStage::kCallable;
            break;
        case SLANG_STAGE_MESH:
            entry.m_nStage = based::eShaderStage::kMesh;
            break;
        case SLANG_STAGE_AMPLIFICATION:
            entry.m_nStage = based::eShaderStage::kTask;
            break;
        }

        if (entry.m_nStage == based::eShaderStage::kCompute)
        {
            pEntry->getComputeThreadGroupSize(3, entry.m_ThreadGroupSize.data());
        }

        slang::FunctionReflection* pFunc = pEntry->getFunction();
        uint32 nNumAttributes = pFunc->getUserAttributeCount();

        for (uint32 j = 0; j < nNumAttributes; ++j)
        {
            slang::UserAttribute* pAttr = pFunc->getUserAttributeByIndex(j);
            std::string strName = pAttr->getName();
            if (strName != "UniformData") continue;

            std::string strTypeName = pAttr->getArgumentValueString(0, nullptr);
            slang::TypeReflection* pTypeRef = pLayout->findTypeByName(strTypeName.c_str());
            assert(pTypeRef && "Invalid type name passed to UniformDataAttribute!");
            if (!pTypeRef)
            {
                fprintf(stderr, "Invalid type name %s passed to UniformDataAttribute!\n", strTypeName.c_str());
                exit(1);
            }

            entry.m_UniformDataType.m_strName = pTypeRef->getName();
            std::vector<std::string> vReflectedPointers;
            bool bResult = ReflectType(entry.m_UniformDataType, *pLayout->getTypeLayout(pTypeRef), vReflectedPointers);
            if (!bResult)
            {
                fprintf(stderr, "Error: Could not generate shader reflection for %s! No file written.\n", *strInput);
                exit(1);
            }
        }
    }

    uint64 nNumParams = pLayout->getParameterCount();
    reflection.m_vBindings.resize(nNumParams);
    for (uint64 i = 0; i < nNumParams; ++i)
    {
        slang::VariableLayoutReflection* pParam = pLayout->getParameterByIndex(i);
        slang::TypeLayoutReflection* pTypeLayout = pParam->getTypeLayout();
        based::ShaderUniformType& uniform = reflection.m_vBindings[i];

        std::vector<std::string> vReflectedPointers;
        bool bResult = ReflectType(uniform, *pTypeLayout, vReflectedPointers);
        uniform.m_strName = SafeName(pParam->getName());
        if (!bResult)
        {
            fprintf(stderr, "Error: Could not generate shader reflection for %s! No file written.\n", *strInput);
            exit(1);
        }
    }

    auto res = rfl::msgpack::save(*strOutput, shaderFile);
    if (!res.has_value())
    {
        fprintf(stderr, "Error: Something went wrong trying to save file at %s!\n", *strOutput);
        exit(1);
    }

    return 0;
}