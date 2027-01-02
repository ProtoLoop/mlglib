#include "FileFetcher.h"

#include <mutex>

#ifdef __EMSCRIPTEN__
#include "Shortcuts.h"

#include <emscripten/fetch.h>
#include <limits>
#else

#include <cerrno>
#include <cstdio>
#endif

namespace
{
class FileCloser
{
public:
    void operator()(std::FILE* file) const
    {
        if(file)
        {
            // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
            std::fclose(file);
        }
    }
};
using FilePtr = std::unique_ptr<std::FILE, FileCloser>;
} // namespace

/// ReleaseFetcher

void
ReleaseFetcher::operator()(FileFetchRequest* rqst) const
{
    if(rqst)
    {
        // Shouldn't be able to release more than once.
        MLG_ASSERT(!rqst->m_Released, "Request has already been released");
        rqst->m_Released = true;
    }
}

/// FileFetchRequest

FileFetchRequest::~FileFetchRequest()
{
#ifdef __EMSCRIPTEN__
    if(m_Fetch)
    {
        // Clear the userData so onError or onSuccess won't access it
        // if closing the fetch triggers those callbacks.
        m_Fetch->userData = nullptr;
        emscripten_fetch_close(m_Fetch);
        m_Fetch = nullptr;
    }
#endif
}

Result<std::span<const std::byte>>
FileFetchRequest::BorrowData() const
{
    MLG_CHECK(!IsPending(), "Request is still pending");
    MLG_CHECK(m_Status != Status::Taken, "Data has already been taken");
    MLG_CHECK(m_Status == Status::Succeeded, "Request did not succeed");

#ifdef __EMSCRIPTEN__
    MLG_CHECK(m_Fetch, "Fetch object is null");
    MLG_CHECK(m_Fetch->numBytes <= std::numeric_limits<size_t>::max(),
        "Data size exceeds maximum allowed size");

    return std::span(recast<const std::byte*>(m_Fetch->data), scast<size_t>(m_Fetch->numBytes));
#else

    return std::span<const std::byte>(m_Data);
#endif
}

Result<std::vector<std::byte>>
FileFetchRequest::TakeData()
{
    MLG_CHECK(!IsPending(), "Request is still pending");
    MLG_CHECK(m_Status != Status::Taken, "Data has already been taken");
    MLG_CHECK(m_Status == Status::Succeeded, "Request did not succeed");

    std::vector<std::byte> data;

#ifdef __EMSCRIPTEN__
    MLG_CHECK(m_Fetch, "Fetch object is null");
    MLG_CHECK(m_Fetch->numBytes <= std::numeric_limits<size_t>::max(),
        "Data size exceeds maximum allowed size");

    const std::span sp =
        std::span(recast<const std::byte*>(m_Fetch->data), scast<size_t>(m_Fetch->numBytes));

    data.assign(sp.begin(), sp.end());

    emscripten_fetch_close(m_Fetch);
    m_Fetch = nullptr;
#else

    data = std::move(m_Data);

#endif

    m_Status = Status::Taken;
    return std::move(data);
}

/// FileFetcher

FileFetcher::FileFetcher()
{
    for(size_t i = 0; i < m_RequestHeap.capacity(); ++i)
    {
        m_RequestHeap.emplace_back();
    }

#ifndef __EMSCRIPTEN__
    for(size_t i = 0; i < kThreadPoolSize; ++i)
    {
        m_ThreadPool.emplace_back(&FileFetcher::Worker, this);
    }
#endif
}

FileFetcher::~FileFetcher()
{
    // Make sure all pending and completed requests have been released before destruction.

#ifndef __EMSCRIPTEN__

    {
        const std::scoped_lock lock(m_QueueMutex);
        m_Stop = true;
        m_WorkerCV.notify_all();
    }

    m_ThreadPool.clear();

    while(!m_RequestQueue.empty())
    {
        auto* request = m_RequestQueue.front();
        m_RequestQueue.pop();
        MLG_ASSERT(request->m_Released, "Request has not been released");
        request->m_Status = FileFetchRequest::Status::Failed;
    }

#endif

#ifndef NDEBUG
    for(auto& request : m_RequestHeap)
    {
        MLG_ASSERT(request.m_Released, "Request has not been released");
    }
#endif
}

Result<FetchRequestPtr>
FileFetcher::Fetch(const FilePath& path)
{
    MLG_INFO("Fetching: {}", path);

    auto it = std::ranges::find_if(m_RequestHeap,
        [](const FileFetchRequest& r)
        { return r.m_Released && r.m_Status == FileFetchRequest::Status::None; });

    MLG_CHECK(it != m_RequestHeap.end(), "Request pool exhausted");

    FileFetchRequest& request = *it;

    MLG_ASSERT(request.m_Released, "Request has not been released");

#ifdef __EMSCRIPTEN__

    // Strip leading slashes from the path
    std::string_view localPath = path;

    while(!localPath.empty() && (localPath.front() == '/' || localPath.front() == '\\'))
    {
        localPath.remove_prefix(1);
    }

    const InlineString<FilePath::kMaxLength> localPathStr(localPath);

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    std::ranges::copy("GET", std::begin(attr.requestMethod));
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
    attr.onsuccess = FileFetcher::onSuccess;
    attr.onerror = FileFetcher::onError;
    attr.userData = &request;

    request.m_Fetch = emscripten_fetch(&attr, localPathStr.c_str());
    MLG_CHECK(request.m_Fetch, "Failed to initiate fetch");

    request.m_Path = localPath;
    request.m_Status = FileFetchRequest::Status::Pending;
    request.m_Released = false;

#else

    request.m_Path = std::string_view(path);
    request.m_Status = FileFetchRequest::Status::Pending;
    request.m_Released = false;

    const std::scoped_lock lock(m_QueueMutex);

    m_RequestQueue.push(&request);

    m_WorkerCV.notify_one();

#endif // __EMSCRIPTEN__

    return FetchRequestPtr(&request);
}

void
FileFetcher::Tick()
{
    for(auto& request : m_RequestHeap)
    {
        if(request.m_Released && !request.IsPending())
        {
#ifdef __EMSCRIPTEN__
            if(request.m_Fetch)
            {
                emscripten_fetch_close(request.m_Fetch);
                request.m_Fetch = nullptr;
            }
#else
            // Release the memory held by the data vector
            auto bye = std::move(request.m_Data);
#endif

            request.m_Path = std::string_view{};
            request.m_Status = FileFetchRequest::Status::None;
        }
    }
}

#ifdef __EMSCRIPTEN__

void
FileFetcher::onSuccess(emscripten_fetch_t* fetch)
{
    FileFetchRequest* request = static_cast<FileFetchRequest*>(fetch->userData);
    if(request == nullptr)
    {
        // request is null in the case where the request dtor was called
        // and the fetch was closed.
        return;
    }

    MLG_INFO("Fetched: {}", request->GetPath());

    request->m_Status = FileFetchRequest::Status::Succeeded;
}

void
FileFetcher::onError(emscripten_fetch_t* fetch)
{
    FileFetchRequest* request = static_cast<FileFetchRequest*>(fetch->userData);
    if(request == nullptr)
    {
        // request is null in the case where the request dtor was called
        // and the fetch was closed.
        return;
    }

    MLG_INFO("Fetch failed: {} - HTTP {}", request->GetPath(), fetch->status);

    request->m_Status = FileFetchRequest::Status::Failed;
}

#else // __EMSCRIPTEN__

void
FileFetcher::Worker(FileFetcher* fetcher)
{
    auto pred = [fetcher] { return fetcher->m_Stop || !fetcher->m_RequestQueue.empty(); };

    while(true)
    {
        FileFetchRequest* request = nullptr;

        {
            std::unique_lock<std::mutex> lock(fetcher->m_QueueMutex);

            fetcher->m_WorkerCV.wait(lock, pred);

            if(fetcher->m_Stop)
            {
                break;
            }

            request = fetcher->m_RequestQueue.front();
            fetcher->m_RequestQueue.pop();
        }

        request->m_Status = DoRead(*request) ? FileFetchRequest::Status::Succeeded
                                             : FileFetchRequest::Status::Failed;
    }
}

Result<>
FileFetcher::DoRead(FileFetchRequest& request)
{
    const FilePtr file(std::fopen(request.GetPath().c_str(), "rb"));
    MLG_CHECK(file, "Failed to open file: {} - {}", request.GetPath(), std::strerror(errno));

    std::vector<std::byte> result;
    std::byte bytes[8192]; // NOLINT(readability-magic-numbers)

    const std::span buffer(bytes);

    for(; !std::feof(file.get());)
    {
        const auto count = std::fread(buffer.data(), 1, buffer.size(), file.get());

        MLG_CHECK(!std::ferror(file.get()),
            "Failed to read file: {} - {}",
            request.GetPath(),
            std::strerror(errno));

        result.append_range(buffer.first(count));
    }

    request.m_Data = std::move(result);

    return Result<>::Ok;
}

#endif // __EMSCRIPTEN__