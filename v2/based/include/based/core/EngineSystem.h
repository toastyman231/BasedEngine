#pragma once

namespace based
{
    // Base class for all types of systems (gameplay, render, compute, etc)
    class IEngineSystem : public NonCopyable
    {
    public:
        static constexpr size_t kMaxNameLength = 32;

        virtual void Update(float fDeltaTime) = 0;

    protected:
        IEngineSystem() = default;
        virtual ~IEngineSystem() = default;

        char m_strSystemName[kMaxNameLength];
    };
}
