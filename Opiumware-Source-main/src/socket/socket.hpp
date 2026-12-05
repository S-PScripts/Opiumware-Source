#include <mach/mach.h>
#include <pthread.h>

#include <vector>
#include <unistd.h>
#include <arpa/inet.h>
#include <zlib.h>
#include <functional>
#include <sstream>
#include <algorithm>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <thread>
#include <memory>
#include "obfuscation/ObfuscateV2.h"

class ThreadPool
{
public:
    explicit ThreadPool(size_t size)
    {
        for (size_t i = 0; i < size; ++i)
        {
            Workers.emplace_back([this]
            {
                while (true)
                {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(Queue);
                        Condition.wait(lock, [this] { return stop || !Tasks.empty(); });
                        if (stop && Tasks.empty())
                            return;
                        task = std::move(Tasks.front());
                        Tasks.pop();
                    }
                    task();
                }
            });
        }
    }

    template<class F>
    void enqueue(F&& f)
    {
        {
            std::unique_lock<std::mutex> lock(Queue);
            Tasks.emplace(std::forward<F>(f));
        }
        Condition.notify_one();
    }

    ~ThreadPool()
    {
        {
            std::unique_lock<std::mutex> lock(Queue);
            stop = true;
        }
        Condition.notify_all();
        for (std::thread &worker : Workers)
            worker.join();
    }

private:
    std::vector<std::thread> Workers;
    std::queue<std::function<void()>> Tasks;
    std::mutex Queue;
    std::condition_variable Condition;
    bool stop = false;
};

ThreadPool g_ThreadPool(std::thread::hardware_concurrency());
void CapCurrentThreadCPU(int percent)
{
    thread_port_t thread = CALL(&pthread_mach_thread_np, pthread_self());

    thread_extended_policy_data_t extended{};
    extended.timeshare = false;
    CALL(&thread_policy_set,
        thread,
        THREAD_EXTENDED_POLICY,
        (thread_policy_t)&extended,
        THREAD_EXTENDED_POLICY_COUNT
    );

    const uint32_t period = 10'000'000;
    uint32_t computation = period * percent / 100;

    thread_time_constraint_policy_data_t policy{};
    policy.period = period;
    policy.computation = computation;
    policy.constraint = period;
    policy.preemptible = true;

    CALL(&thread_policy_set,
        thread,
        THREAD_TIME_CONSTRAINT_POLICY,
        (thread_policy_t)&policy,
        THREAD_TIME_CONSTRAINT_POLICY_COUNT
    );
}

class SocketWrapper
{
    int Fd;

public:
    explicit SocketWrapper(int fd_) : Fd(fd_) {}
    ~SocketWrapper()
    {
        if (Fd >= 0)
            close(Fd);
    }
    int Get() const { return Fd; }

    SocketWrapper(const SocketWrapper &) = delete;
    SocketWrapper &operator=(const SocketWrapper &) = delete;

    SocketWrapper(SocketWrapper &&other) noexcept : Fd(other.Fd) { other.Fd = -1; }
    SocketWrapper &operator=(SocketWrapper &&other) noexcept
    {
        if (this != &other)
        {
            if (Fd >= 0)
                close(Fd);
            Fd = other.Fd;
            other.Fd = -1;
        }
        return *this;
    }
};

std::vector<unsigned char> DecompressData(const std::vector<unsigned char> &CompressedData)
{
    if (CompressedData.empty()) return {};

    z_stream stream;
    stream.zalloc = Z_NULL;
    stream.zfree = Z_NULL;
    stream.opaque = Z_NULL;
    stream.avail_in = CompressedData.size();
    stream.next_in = (Bytef *)CompressedData.data();

    if (inflateInit(&stream) != Z_OK) return {};

    std::vector<unsigned char> Decompressed;
    size_t ChunkSize = 16384;
    int ret;

    do {
        Decompressed.resize(Decompressed.size() + ChunkSize);
        stream.avail_out = ChunkSize;
        stream.next_out = &Decompressed[stream.total_out];

        ret = CALL(&inflate, &stream, Z_NO_FLUSH);
        
        switch (ret) {
            case Z_NEED_DICT:
            case Z_DATA_ERROR:
            case Z_MEM_ERROR:
                CALL(&inflateEnd, &stream);
                return {};
        }
    } while (ret != Z_STREAM_END);

    CALL(&inflateEnd, &stream);
    Decompressed.resize(stream.total_out);
    return Decompressed;
}

void ProcessClient(int ClientFd)
{
    SocketWrapper ClientSocket(ClientFd);
    std::vector<unsigned char> EncryptedData;
    EncryptedData.reserve(8192);
    std::vector<unsigned char> Buffer(16384); 

    while (true)
    {
        ssize_t BytesRead = CALL(&read, ClientSocket.Get(), Buffer.data(), Buffer.size());
        if (BytesRead <= 0)
            break;
        EncryptedData.insert(EncryptedData.end(), Buffer.begin(), Buffer.begin() + BytesRead);
    }

    if (!EncryptedData.empty())
    {
        try
        {
            std::vector<unsigned char> DecompressedData = DecompressData(EncryptedData);
            if (!DecompressedData.empty())
            {
                std::string MessageReceived(DecompressedData.begin(), DecompressedData.end());
                const char* Key = OBF("OpiumwareScript"); 
                size_t KeyLen = strlen(Key); 
                size_t Pos = MessageReceived.find(Key);

                if (Pos != std::string::npos)
                {
                    std::string Script = MessageReceived.substr(Pos + KeyLen);
                    {
                        std::lock_guard<std::mutex> lock(SocketMutex);
                        ScriptQueue.emplace_back(std::move(Script));
                    }
                }
            }
        }
        catch (const std::exception &e)
        {
            CALL(&printf, OBF("\033[31m[ * ] Error processing data: %s\033[0m\n"), e.what());
        }
    }
}

namespace Socket
{
    void InitializeConnection()
    {
        int Port = 8392;

        while (Port <= 8397)
        {
            int ServerFd = CALL(&socket, AF_INET, SOCK_STREAM, 0);
            if (ServerFd == -1)
            {
                CALL(&printf, OBF("\033[31mSocket creation failed for port %d\033[0m\n"), Port);
                ++Port;
                continue;
            }

            int enable = 1;
            CALL(&setsockopt, ServerFd, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int));

            sockaddr_in Address{};
            Address.sin_family = AF_INET;
            Address.sin_addr.s_addr = INADDR_ANY;
            Address.sin_port = htons(Port);

            if (CALL(&bind, ServerFd, (struct sockaddr *)&Address, sizeof(Address)) != 0)
            {
                CALL(&printf, OBF("\033[33m[ Communication ] Port %d unavailable, trying next port...\033[0m\n"), Port);
                close(ServerFd);
                ++Port;
                continue;
            }

            if (CALL(&listen, ServerFd, 128) < 0)
            {
                CALL(&perror, OBF("\033[31mListen failed\033[0m\n"));
                close(ServerFd);
                ++Port;
                continue;
            }

            CALL(&printf, OBF("\033[32m[ Communication ] Listening on port %d...\033[0m\n"), Port);

            while (true)
            {
                sockaddr_in ClientAddr{};
                socklen_t AddrLen = sizeof(ClientAddr);
                int NewSocket = CALL(&accept, ServerFd, (struct sockaddr *)&ClientAddr, &AddrLen);

                if (NewSocket < 0)
                {
                    if (errno == EMFILE || errno == ENFILE)
                    {
                        CALL(&printf, OBF("\033[31mToo many open files, moving to next port...\033[0m\n"));
                        close(ServerFd);
                        ++Port;
                        break;
                    }
                    CALL(&perror, OBF("\033[31maccept failed\033[0m\n"));
                    continue;
                }

                g_ThreadPool.enqueue([NewSocket]()
                { 
                    CapCurrentThreadCPU(20); 
                    ProcessClient(NewSocket); 
                });
            }
        }
        CALL(&printf, OBF("\033[31mNo available ports found.\033[0m\n"));
    }
}
