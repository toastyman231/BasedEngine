#pragma once
#include "Engine.h"

namespace based
{
    class Time final
    {
        friend class Engine;
    public:
        static constexpr float kMaxDeltaTime = 0.25f;
        
        static double GetTime()
        {
            return m_dTime;
        }

        static double GetUnscaledTime()
        {
            return m_dUnscaledTime;
        }

        static float DeltaTime()
        {
            return m_fDeltaTime;
        }

        static float UnscaledDeltaTime()
        {
            return m_fUnscaledDeltaTime;
        }

        static float TimeScale()
        {
            return m_fTimeScale;
        }

        static void SetTimeScale(float timeScale)
        {
            if (timeScale < 0.f) return;
            m_fTimeScale = timeScale;
        }
        
    private:
        Time() = default;
        ~Time() = default;
            
        inline static double m_dLastFrameTime = 0.0;
        inline static double m_dUnscaledLastFrameTime = 0.0;
        inline static double m_dUnscaledTime = 0.0;
        inline static double m_dTime = 0.0;
        inline static float  m_fDeltaTime = 0.0;
        inline static float  m_fUnscaledDeltaTime = 0.0;
        inline static float  m_fTimeScale = 1.0;
        inline static uint64 m_nTicks = 0;

        static void SetDelta(float delta)
        {
            m_dLastFrameTime = m_dTime;
            m_fDeltaTime = delta;
        }

        static void SetUnscaledDelta(float dt)
        {
            m_dUnscaledLastFrameTime = m_dUnscaledTime;
            m_fUnscaledDeltaTime = dt;
        }

        static void UpdateUnscaledTime()
        {
            m_dUnscaledTime = static_cast<double>(PlatformEngine::GetEngineTicks()) / 1000.0;
        }

        static void UpdateTime()
        {
            m_dTime += m_fUnscaledDeltaTime * m_fTimeScale;
        }
    };
}
