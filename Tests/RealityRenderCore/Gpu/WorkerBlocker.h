#pragma once

#include <RealityCore/Threading/ThreadPool.h>

#include <atomic>
#include <chrono>
#include <thread>

// Keeps a worker busy until released, so that what is submitted behind it stays pending.
class WorkerBlocker
{
public:
    explicit WorkerBlocker(reality::core::ThreadPool& workers)
    {
        m_task = workers.Submit(
            [this]
            {
                m_hasStarted = true;
                while (!m_isReleased)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            });
        while (!m_hasStarted)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        m_workers = &workers;
    }

    ~WorkerBlocker()
    {
        Release();
        m_workers->Wait(m_task);
    }

    WorkerBlocker(const WorkerBlocker&) = delete;
    WorkerBlocker& operator=(const WorkerBlocker&) = delete;

    void Release() noexcept { m_isReleased = true; }

private:
    reality::core::ThreadPool* m_workers = nullptr;
    reality::core::TaskHandle m_task;
    std::atomic<bool> m_hasStarted{false};
    std::atomic<bool> m_isReleased{false};
};
