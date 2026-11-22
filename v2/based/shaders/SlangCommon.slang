module SlangCommon;

[__AttributeUsage(_AttributeTargets.Function)]
struct UniformDataAttribute
{
    string TypeName;
};