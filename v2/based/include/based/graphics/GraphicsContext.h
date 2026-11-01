#pragma once

namespace based {
    enum class eQueueType : uint8;
}

namespace based
{
    class IGpuBuffer;

    using SubmitHandle = void*;

    enum class eTransferDirection : uint8
    {
        kHostToDevice,
        kDeviceToHost
    };

    class IGraphicsContext : public NonCopyable
    {
    public:
        IGraphicsContext() = default;
        virtual ~IGraphicsContext() = default;

        static constexpr uint32 kMaxBufferElements = std::numeric_limits<uint32>::max();

        // Run once at thread startup
        virtual void Initialize() = 0;
        // Run once per frame before doing any rendering
        virtual void BeginRender() = 0;

        /**
         * Host->Device: Copies pData to pBuffer
         * Device->Host: Copies pBuffer to pData
         * Device->Device: Copies pBuffer to pData (another buffer)
         * @param pDest Buffer to copy to
         * @param pSource Buffer to copy from
         * @param stFirstElementIndex Index of the element to start copying from (default 0)
         * @param stNumElementsToCopy Number of elements to copy (including the starting one) (default as many as possible)
         * @param bImmediateCopy Whether to submit a transfer command immediately, or allow it to sit in the async queue
         */
        virtual void CopyBuffer(
            IGpuBuffer* pDest, IGpuBuffer* pSource, uint32 stFirstElementIndex = 0,
            size_t stNumElementsToCopy = kMaxBufferElements, bool bImmediateCopy = false) = 0;

        // TODO: Should this mean "Submit all queues in the precalculated order" or "submit the current open queue"? 
        //virtual SubmitHandle Submit(eQueueType nType, bool bSignalCompletion) = 0;

    protected:
        bool m_bInRender = false;
        bool m_bInitialized = false;
    };
}
