#pragma once

namespace based
{
    class IPlatformShader
    {
    public:
        virtual bool IsProperlyInitialized() const = 0;
    };
}
