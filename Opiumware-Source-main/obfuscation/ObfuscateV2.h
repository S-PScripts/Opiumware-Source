#ifndef OBFUSHEADER_H
#define OBFUSHEADER_H

#pragma once

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wdeprecated-volatile"
#endif

#ifndef NORMAL
#define NORMAL 0
#endif

#ifndef THREADLOCAL
#define THREADLOCAL 1
#endif

#ifndef CONST_ENCRYPTION
#define CONST_ENCRYPTION 1
#endif

#ifndef CONST_ENCRYPT_MODE
#define CONST_ENCRYPT_MODE NORMAL
#endif

#ifndef CFLOW_CONST_DECRYPTION
#define CFLOW_CONST_DECRYPTION 0
#endif

#ifndef CFLOW_BRANCHING
#define CFLOW_BRANCHING 0
#endif

#ifndef INDIRECT_BRANCHING
#define INDIRECT_BRANCHING 0
#endif

#ifndef FAKE_SIGNATURES
#define FAKE_SIGNATURES 0
#endif

#ifndef INLINE_STD
#define INLINE_STD 1
#endif

#ifndef KERNEL_MODE
#define KERNEL_MODE 0
#endif

#if defined(_MSC_VER) && !defined(__clang__) && !defined(__llvm__)
#define _MSVC
#elif defined(__GNUC__) || defined(__clang__) || defined(__llvm__)
#define _GNUC
#elif defined(__TINYC__)
#define _TCC
#endif

#if defined(i386) || defined(__i386__) || defined(__i386) || defined(_M_IX86)
#define x86_32
#elif defined(__x86_64__) || defined(_M_X64) || defined(x86_64)
#define x86_64
#elif defined(__aarch64__) || defined(_M_ARM64)
#define ARM64
#elif defined(_M_ARM)
#define ARM
#endif

#if defined(_WIN64) || defined(WIN64) || defined(WIN32) || defined(_WIN32) || defined(__WIN32__) || defined(__NT__)
#define _WINDOWS
#elif defined(__linux__) || defined(__ANDROID__)
#define _LINUX
#elif defined(__APPLE__)
#define _APPLE
#endif

#ifdef __TINYC__
#error Obfusheader does not support TCC. Consider https://github.com/DosX-dev/obfus.h instead.
#endif

#if !defined(OBF_UNSUPPORTED) && !defined(_MSVC) && !defined(_GNUC)
#error Unsupported compiler. Define OBF_UNSUPPORTED if you want to force this header on anyway.
#endif

#if defined(_MSC_VER)
#define INLINE __forceinline
#define NOINLINE __declspec(noinline)
#define SECTION(x) __declspec(allocate(x))
#else
#define INLINE inline __attribute__((always_inline))
#define NOINLINE __attribute__((noinline))
#define SECTION(x) __attribute__((section(x)))
#endif

#ifdef __cplusplus
#define CAST(T, v) static_cast<T>(v)
#define RCAST(T, v) reinterpret_cast<T>(v)
#define CCAST(T, v) const_cast<T>(v)
#else
#include <stddef.h>
#include <stdint.h>
#define CAST(T, v) ((T)(v))
#define RCAST(T, v) ((T)(uintptr_t)(v))
#define CCAST(T, v) ((T)(uintptr_t)(v))
#endif

#define FAKE_SIG(name, section, sig) \
    SECTION(section) static volatile const char* name = (const char*)(sig)

#if defined(_WINDOWS) && !KERNEL_MODE
#include <windows.h>
#elif defined(_LINUX) || defined(__ANDROID__)
#include <dlfcn.h>
#endif

#ifdef __cplusplus

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace obf
{
    inline constexpr std::uint64_t ctime_entropy =
        static_cast<std::uint64_t>(__TIME__[0] + __TIME__[1] + __TIME__[3] + __TIME__[4] + __TIME__[6] + __TIME__[7]);

    constexpr std::uint64_t mix_seed(std::uint64_t value) noexcept
    {
        value ^= value >> 33u;
        value *= 0xff51afd7ed558ccdULL;
        value ^= value >> 33u;
        value *= 0xc4ceb9fe1a85ec53ULL;
        value ^= value >> 33u;
        return value;
    }

    constexpr std::uint64_t make_key(std::uint64_t line, std::uint64_t counter) noexcept
    {
        return mix_seed((line << 32u) ^ counter ^ ctime_entropy ^ 0x9e3779b97f4a7c15ULL) | 0x0101010101010101ULL;
    }

    template <typename T>
    using clean_type = std::remove_cv_t<std::remove_reference_t<T>>;

    template <typename T>
    using result_t = std::decay_t<T>;

    INLINE void compiler_barrier() noexcept
    {
#if defined(_GNUC)
        asm volatile("" ::: "memory");
#else
        std::atomic_signal_fence(std::memory_order_seq_cst);
#endif
    }

    INLINE void escape(const void* value) noexcept
    {
#if defined(_GNUC)
        asm volatile("" : : "g"(value) : "memory");
#else
        (void)value;
        compiler_barrier();
#endif
    }

    template <typename T>
    NOINLINE T opaque_value(T value) noexcept
    {
#if defined(_GNUC)
        if constexpr (std::is_pointer_v<T> || std::is_integral_v<T>)
        {
            asm volatile("" : "+r"(value) : : "memory");
            return value;
        }
        else if constexpr (std::is_enum_v<T>)
        {
            using underlying = std::underlying_type_t<T>;
            underlying raw = static_cast<underlying>(value);
            asm volatile("" : "+r"(raw) : : "memory");
            return static_cast<T>(raw);
        }
#endif

        volatile T copy = value;
        compiler_barrier();
        return copy;
    }

    template <typename T>
    INLINE void secure_zero(T* data, std::size_t count) noexcept
    {
        volatile T* volatile_data = data;

        for (std::size_t i = 0; i < count; ++i)
            volatile_data[i] = T{};

        compiler_barrier();
    }

    template <typename T, T Value>
    INLINE constexpr T ensure_constexpr() noexcept
    {
        return Value;
    }

    template <typename T, std::size_t N>
    constexpr std::size_t getsize(const T (&)[N]) noexcept
    {
        return N;
    }

    template <typename T>
    constexpr std::size_t getsize(T) noexcept
    {
        return 1;
    }

    template <typename T, std::size_t N>
    constexpr clean_type<T> gettype(const T (&)[N]) noexcept;

    template <typename T>
    constexpr clean_type<T> gettype(T) noexcept;

    template <typename T, bool IsEnum = std::is_enum_v<T>, bool IsBool = std::is_same_v<T, bool>>
    struct storage_word_impl;

    template <typename T>
    struct storage_word_impl<T, false, false>
    {
        using type = std::make_unsigned_t<T>;
    };

    template <typename T>
    struct storage_word_impl<T, false, true>
    {
        using type = std::uint8_t;
    };

    template <typename T>
    struct storage_word_impl<T, true, false>
    {
        using type = std::make_unsigned_t<std::underlying_type_t<T>>;
    };

    template <typename T>
    struct storage_word
    {
        using value_type = clean_type<T>;
        static_assert(std::is_integral_v<value_type> || std::is_enum_v<value_type>,
            "OBF only supports integral/enum literals and character arrays.");

        using type = typename storage_word_impl<value_type>::type;
    };

    template <typename T, std::size_t Size, std::uint64_t Key>
    class basic_obfuscator
    {
    public:
        using value_type = clean_type<T>;
        using storage_type = typename storage_word<value_type>::type;

        constexpr explicit basic_obfuscator(const value_type (&data)[Size]) noexcept
        {
            for (std::size_t i = 0; i < Size; ++i)
                m_data[i] = crypt(data[i], i);
        }

        constexpr explicit basic_obfuscator(value_type value) noexcept
        {
            static_assert(Size == 1, "Scalar constructor is only valid for Size == 1.");
            m_data[0] = crypt(value, 0);
        }

        ~basic_obfuscator() noexcept
        {
            secure_zero(m_data, Size);
            m_encrypted = true;
        }

        INLINE value_type* decrypt() noexcept
        {
            if (m_encrypted)
            {
                toggle();
                m_encrypted = false;
            }

            compiler_barrier();
            escape(m_data);
            return opaque_value(m_data);
        }

        INLINE const value_type* decrypt() const noexcept
        {
            return const_cast<basic_obfuscator*>(this)->decrypt();
        }

        INLINE void encrypt() noexcept
        {
            if (!m_encrypted)
            {
                toggle();
                m_encrypted = true;
            }

            compiler_barrier();
        }

        INLINE bool is_encrypted() const noexcept
        {
            return m_encrypted;
        }

        INLINE operator value_type*() noexcept
        {
            return decrypt();
        }

        INLINE operator const value_type*() const noexcept
        {
            return decrypt();
        }

        template <std::size_t S = Size, typename = std::enable_if_t<S == 1>>
        INLINE operator value_type() noexcept
        {
            return opaque_value(decrypt()[0]);
        }

        template <std::size_t S = Size, typename = std::enable_if_t<S == 1>>
        INLINE operator value_type() const noexcept
        {
            return opaque_value(decrypt()[0]);
        }

    private:
        static constexpr storage_type key_mask(std::size_t index) noexcept
        {
            const std::uint64_t stream = mix_seed(Key + (index * 0x9e3779b97f4a7c15ULL));
            storage_type result = 0;

            for (std::size_t byte = 0; byte < sizeof(storage_type); ++byte)
            {
                result |= static_cast<storage_type>(((stream >> ((byte % 8u) * 8u)) & 0xffu) << (byte * 8u));
            }

            return result;
        }

        static constexpr storage_type to_storage(value_type value) noexcept
        {
            if constexpr (std::is_same_v<value_type, bool>)
            {
                return value ? 1u : 0u;
            }
            else if constexpr (std::is_enum_v<value_type>)
            {
                using underlying = std::underlying_type_t<value_type>;
                return static_cast<storage_type>(static_cast<underlying>(value));
            }
            else
            {
                return static_cast<storage_type>(value);
            }
        }

        static constexpr value_type from_storage(storage_type value) noexcept
        {
            if constexpr (std::is_same_v<value_type, bool>)
            {
                return value != 0;
            }
            else if constexpr (std::is_enum_v<value_type>)
            {
                using underlying = std::underlying_type_t<value_type>;
                return static_cast<value_type>(static_cast<underlying>(value));
            }
            else
            {
                return static_cast<value_type>(value);
            }
        }

        static constexpr value_type crypt(value_type value, std::size_t index) noexcept
        {
            return from_storage(static_cast<storage_type>(to_storage(value) ^ key_mask(index)));
        }

        INLINE void toggle() noexcept
        {
            compiler_barrier();

            for (std::size_t i = 0; i < Size; ++i)
                m_data[i] = crypt(m_data[i], i);

            compiler_barrier();
            escape(m_data);
        }

        bool m_encrypted{true};
        value_type m_data[Size]{};
    };

    template <typename T>
    INLINE T hide_ptr(T ptr) noexcept
    {
        return opaque_value(ptr);
    }
}

#define CONSTEXPR(x) obf::ensure_constexpr<decltype(x), (x)>()
#define CTimeSeed (obf::make_key(__LINE__, __COUNTER__))
#define RND(Min, Max) ((Min) + (CTimeSeed % ((Max) - (Min) + 1)))
#define _RND RND(1, 10)
#define _TRUE 1
#define _FALSE 0
#define XOR(x, y) ((x) ^ (y))

#define BLOCK_COND(cond, block) \
    if (cond)                   \
    {                           \
        block;                  \
    }
#define BLOCK_TRUE(block) BLOCK_COND(_TRUE, block)
#define BLOCK_FALSE(block) BLOCK_COND(_FALSE, block)

#define INDIRECT_BRANCH
#define SEGFAULT (*(int*)RND(0, 0x7FFFFF))

static INLINE int int_proxy(long long value)
{
    return static_cast<int>(value);
}

static INLINE void obfusheader_watermark_hook(const char*) {}
typedef volatile void (*draw_ptr)(const char*);
static volatile draw_ptr obfusheader_watermark_orig = (draw_ptr)obfusheader_watermark_hook;

#define WATERMARK(...)                                                \
    do                                                                \
    {                                                                 \
        const char* data[] = {__VA_ARGS__};                           \
        for (int i = 0; i < (int)(sizeof(data) / sizeof(data[0])); ++i) \
            obfusheader_watermark_orig(data[i]);                      \
    } while (0)

#define OBF_DETAIL_TYPE(x) obf::clean_type<decltype(obf::gettype(x))>
#define OBF_DETAIL_SIZE(x) obf::getsize(x)
#define OBF_DETAIL_KEY obf::make_key(__LINE__, __COUNTER__)

#define OBF_KEY_NORMAL(x, type, size, key)             \
    []() -> auto&                                      \
    {                                                  \
        static auto storage = obf::basic_obfuscator<type, size, key>(x); \
        return storage;                                \
    }()

#define OBF_KEY_THREADLOCAL(x, type, size, key)        \
    []() -> auto&                                      \
    {                                                  \
        thread_local auto storage = obf::basic_obfuscator<type, size, key>(x); \
        return storage;                                \
    }()

#define MAKEOBF_NORMAL(x) OBF_KEY_NORMAL(x, OBF_DETAIL_TYPE(x), OBF_DETAIL_SIZE(x), OBF_DETAIL_KEY)
#define MAKEOBF_THREADLOCAL(x) OBF_KEY_THREADLOCAL(x, OBF_DETAIL_TYPE(x), OBF_DETAIL_SIZE(x), OBF_DETAIL_KEY)

#if CONST_ENCRYPTION
#if CONST_ENCRYPT_MODE == NORMAL
#define MAKEOBF(x) MAKEOBF_NORMAL(x)
#elif CONST_ENCRYPT_MODE == THREADLOCAL
#define MAKEOBF(x) MAKEOBF_THREADLOCAL(x)
#else
#error CONST_ENCRYPT_MODE must be NORMAL or THREADLOCAL.
#endif
#define OBFC(x) (static_cast<obf::result_t<decltype(x)>>(MAKEOBF(x)))
#define OBF(x) (static_cast<obf::result_t<decltype(x)>>(MAKEOBF(x)))
#else
#define MAKEOBF(x) (x)
#define OBFC(x) (x)
#define OBF(x) (x)
#endif

#define HIDE_PTR(ptr) (obf::hide_ptr((ptr)))
#define CALL(ptr, ...) (HIDE_PTR(ptr)(__VA_ARGS__))

#if defined(__linux__) || defined(__ANDROID__)
#define CALL_EXPORT(mtd, def, ...) RCAST(def, dlsym(RTLD_DEFAULT, OBF(mtd)))(__VA_ARGS__)
#elif defined(_WINDOWS) && !KERNEL_MODE
#define CALL_EXPORT(lib, mtd, def, ...) RCAST(def, GetProcAddress(GetModuleHandleA(OBF(lib)), OBF(mtd)))(__VA_ARGS__)
#endif

#else

#define CTimeSeed (((__COUNTER__ + __LINE__) * 2654435761u))
#define RND(Min, Max) ((Min) + (CTimeSeed % ((Max) - (Min) + 1)))
#define _RND RND(1, 10)
#define _TRUE 1
#define _FALSE 0
#define XOR(x, y) ((x) ^ (y))

static INLINE void obfusheader_watermark_hook(const char*) {}
typedef volatile void (*draw_ptr)(const char*);
static volatile draw_ptr obfusheader_watermark_orig = (draw_ptr)obfusheader_watermark_hook;

#define WATERMARK(...)                                                \
    do                                                                \
    {                                                                 \
        const char* data[] = {__VA_ARGS__};                           \
        for (int i = 0; i < (int)(sizeof(data) / sizeof(data[0])); ++i) \
            obfusheader_watermark_orig(data[i]);                      \
    } while (0)

#define OBF(x) (x)
#define OBFC(x) (x)
#define MAKEOBF(x) (x)
#define HIDE_PTR(ptr) (ptr)
#define CALL(ptr, ...) ((ptr)(__VA_ARGS__))

#if defined(__linux__) || defined(__ANDROID__)
#define CALL_EXPORT(mtd, def) ((def)(dlsym(RTLD_DEFAULT, (mtd))))
#elif defined(_WINDOWS) && !KERNEL_MODE
#define CALL_EXPORT(lib, mtd, def) ((def)(GetProcAddress(GetModuleHandleA((lib)), (mtd))))
#endif

#endif

#if INLINE_STD

static INLINE void inline_strcpy(char* dest, const char* src)
{
    while ((*dest++ = *src++) != 0)
    {
    }
}

static INLINE unsigned long inline_strtoul(const char* nptr, char** endptr)
{
    while (*nptr == ' ' || *nptr == '\t' || *nptr == '\n' || *nptr == '\r' || *nptr == '\f' || *nptr == '\v')
        ++nptr;

    int base = 10;
    if (nptr[0] == '0' && (nptr[1] == 'x' || nptr[1] == 'X'))
    {
        base = 16;
        nptr += 2;
    }

    const char* current = nptr;
    unsigned long result = 0;

    while (*current != 0)
    {
        unsigned long digit = 0;

        if (*current >= '0' && *current <= '9')
            digit = (unsigned long)(*current - '0');
        else if (base == 16 && *current >= 'a' && *current <= 'f')
            digit = (unsigned long)(*current - 'a' + 10);
        else if (base == 16 && *current >= 'A' && *current <= 'F')
            digit = (unsigned long)(*current - 'A' + 10);
        else
            break;

        if (digit >= (unsigned long)base)
            break;

        result = result * (unsigned long)base + digit;
        ++current;
    }

    if (endptr != NULL)
        *endptr = (char*)current;

    return result;
}

static INLINE size_t inline_strlen(const char* str)
{
    const char* s = str;
    while (*s != 0)
        ++s;
    return (size_t)(s - str);
}

static INLINE char* inline_strncat(char* dest, const char* src, size_t n)
{
    char* out = dest;

    while (*out != 0)
        ++out;

    while (n > 0 && *src != 0)
    {
        *out++ = *src++;
        --n;
    }

    *out = 0;
    return dest;
}

static INLINE int inline_strcmp(const char* s1, const char* s2)
{
    while (*s1 != 0 && *s1 == *s2)
    {
        ++s1;
        ++s2;
    }

    return (int)((unsigned char)*s1 - (unsigned char)*s2);
}

static INLINE int inline_strncmp(const char* s1, const char* s2, size_t n)
{
    while (n > 0)
    {
        const unsigned char u1 = (unsigned char)*s1++;
        const unsigned char u2 = (unsigned char)*s2++;

        if (u1 != u2)
            return (int)(u1 - u2);

        if (u1 == 0)
            return 0;

        --n;
    }

    return 0;
}

static INLINE char* inline_strstr(const char* s, const char* find)
{
    if (*find == 0)
        return (char*)s;

    const char first = *find++;
    const size_t len = inline_strlen(find);

    while (*s != 0)
    {
        if (*s == first && inline_strncmp(s + 1, find, len) == 0)
            return (char*)s;
        ++s;
    }

    return NULL;
}

#endif

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif
