#pragma once

#include "Containers.h"
#include "FilePath.h"
#include "InlineQueue.h"
#include "Result.h"

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <vector>

#ifdef __EMSCRIPTEN__
struct emscripten_fetch_t;
#endif

class FileFetcher;

class FileFetchRequest
{
public:
    FileFetchRequest() = default;

    ~FileFetchRequest();
    FileFetchRequest(const FileFetchRequest&) = delete;
    FileFetchRequest& operator=(const FileFetchRequest&) = delete;
    FileFetchRequest(FileFetchRequest&&) = delete;
    FileFetchRequest& operator=(FileFetchRequest&&) = delete;

    bool IsPending() const { return m_Status == Status::Pending; }

    /// Borrows the fetched bytes without consuming the request.
    /// Requires a successful request whose data has not been taken.
    /// The returned span is valid until TakeData() succeeds or the request is released.
    /// The FileFetcher must outlive the request and any use of the span.
    Result<std::span<const std::byte>> BorrowData() const; // FIXME(KB) - implement borrowing semantics correctly

    /// Returns independently owned bytes and consumes the request's data.
    /// Requires a successful request whose data has not been taken.
    /// Moves the native buffer, or copies the browser buffer and closes the fetch.
    /// On success, any previous spans borrowed from GetData() become invalid.
    /// On failure, leaves the request unchanged.
    /// Does not release the request's pool slot. Release the FetchRequestPtr to do that.
    Result<std::vector<std::byte>> TakeData();

private:
    friend class FileFetcher;
    friend class ReleaseFetcher;

    const InlineString<FilePath::kMaxLength>& GetPath() const { return m_Path; }

    enum class Status
    {
        None,
        Pending,
        Succeeded,
        Failed,
        Taken
    };

    InlineString<FilePath::kMaxLength> m_Path;

#ifdef __EMSCRIPTEN__
    emscripten_fetch_t* m_Fetch{ nullptr };
#else
    std::vector<std::byte> m_Data;
#endif
    std::atomic<Status> m_Status{ Status::None };

    // If true then there are no outstanding references to this request and it can be safely reused
    // once it is no longer pending.
    bool m_Released{ true };
};

// Custom deleter used with std::unique_ptr so we can allocate fetch requests from
// a pool and still enforce ownership semantics.
class ReleaseFetcher
{
public:
    void operator()(FileFetchRequest* rqst) const;
};

using FetchRequestPtr = std::unique_ptr<FileFetchRequest, ReleaseFetcher>;

class FileFetcher
{
public:
    FileFetcher();
    ~FileFetcher();
    FileFetcher(const FileFetcher&) = delete;
    FileFetcher& operator=(const FileFetcher&) = delete;
    FileFetcher(FileFetcher&&) = delete;
    FileFetcher& operator=(FileFetcher&&) = delete;

    Result<FetchRequestPtr> Fetch(const FilePath& path);

    /// Called periodically to process completed requests and perform any necessary cleanup.
    void Tick();

private:

#ifdef __EMSCRIPTEN__
    static void onSuccess(emscripten_fetch_t* fetch);
    static void onError(emscripten_fetch_t* fetch);
#endif

    static constexpr size_t kRequestHeapSize = 256;
    static constexpr size_t kThreadPoolSize = 4;

    static void Worker(FileFetcher* fetcher);

    static Result<> DoRead(FileFetchRequest& request);

    BoundedVector<FileFetchRequest> m_RequestHeap{ kRequestHeapSize };

    std::mutex m_QueueMutex;

#ifndef __EMSCRIPTEN__
    std::condition_variable m_WorkerCV;
    bool m_Stop{ false };

    InlineVector<std::jthread, kThreadPoolSize> m_ThreadPool;
    InlineQueue<FileFetchRequest*, kRequestHeapSize> m_RequestQueue;
#endif

};