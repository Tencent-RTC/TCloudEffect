#include "UserSigSigner.h"

#include <cstdint>
#include <cstring>
#include <ctime>
#include <string>

namespace usersig {
namespace {

/* ------------------------------------------------------------- SHA-256 */

const uint32_t kK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

inline uint32_t Rotr(uint32_t value, uint32_t bits) {
    return (value >> bits) | (value << (32 - bits));
}

class Sha256 {
public:
    Sha256() { Reset(); }

    void Update(const unsigned char* data, std::size_t length) {
        totalBytes_ += length;
        while (length > 0) {
            const std::size_t take = (length < 64 - bufferLength_) ? length : 64 - bufferLength_;
            std::memcpy(buffer_ + bufferLength_, data, take);
            bufferLength_ += take;
            data += take;
            length -= take;
            if (bufferLength_ == 64) {
                Transform(buffer_);
                bufferLength_ = 0;
            }
        }
    }

    void Final(unsigned char out[32]) {
        const uint64_t bitLength = totalBytes_ * 8;
        unsigned char padding[72] = {0x80};
        const std::size_t padLength =
            (bufferLength_ < 56) ? (56 - bufferLength_) : (120 - bufferLength_);
        UpdateRaw(padding, padLength);
        unsigned char lengthBytes[8];
        for (int i = 0; i < 8; ++i) {
            lengthBytes[7 - i] = static_cast<unsigned char>((bitLength >> (8 * i)) & 0xff);
        }
        UpdateRaw(lengthBytes, 8);
        for (int i = 0; i < 8; ++i) {
            out[4 * i] = static_cast<unsigned char>((state_[i] >> 24) & 0xff);
            out[4 * i + 1] = static_cast<unsigned char>((state_[i] >> 16) & 0xff);
            out[4 * i + 2] = static_cast<unsigned char>((state_[i] >> 8) & 0xff);
            out[4 * i + 3] = static_cast<unsigned char>(state_[i] & 0xff);
        }
    }

private:
    void Reset() {
        state_[0] = 0x6a09e667u;
        state_[1] = 0xbb67ae85u;
        state_[2] = 0x3c6ef372u;
        state_[3] = 0xa54ff53au;
        state_[4] = 0x510e527fu;
        state_[5] = 0x9b05688cu;
        state_[6] = 0x1f83d9abu;
        state_[7] = 0x5be0cd19u;
        bufferLength_ = 0;
        totalBytes_ = 0;
    }

    void UpdateRaw(const unsigned char* data, std::size_t length) {
        while (length > 0) {
            const std::size_t take = (length < 64 - bufferLength_) ? length : 64 - bufferLength_;
            std::memcpy(buffer_ + bufferLength_, data, take);
            bufferLength_ += take;
            data += take;
            length -= take;
            if (bufferLength_ == 64) {
                Transform(buffer_);
                bufferLength_ = 0;
            }
        }
    }

    void Transform(const unsigned char block[64]) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[4 * i]) << 24) |
                   (static_cast<uint32_t>(block[4 * i + 1]) << 16) |
                   (static_cast<uint32_t>(block[4 * i + 2]) << 8) |
                   static_cast<uint32_t>(block[4 * i + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t temp1 = h + s1 + ch + kK[i] + w[i];
            const uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }
        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    uint32_t state_[8];
    unsigned char buffer_[64];
    std::size_t bufferLength_;
    uint64_t totalBytes_;
};

void HmacSha256(const std::string& key, const unsigned char* message, std::size_t length,
                unsigned char out[32]) {
    unsigned char keyBlock[64] = {0};
    if (key.size() > 64) {
        unsigned char digest[32];
        Sha256 hash;
        hash.Update(reinterpret_cast<const unsigned char*>(key.data()), key.size());
        hash.Final(digest);
        std::memcpy(keyBlock, digest, sizeof(digest));
    } else {
        std::memcpy(keyBlock, key.data(), key.size());
    }

    unsigned char innerPad[64];
    unsigned char outerPad[64];
    for (int i = 0; i < 64; ++i) {
        innerPad[i] = static_cast<unsigned char>(keyBlock[i] ^ 0x36);
        outerPad[i] = static_cast<unsigned char>(keyBlock[i] ^ 0x5c);
    }

    unsigned char innerDigest[32];
    Sha256 inner;
    inner.Update(innerPad, sizeof(innerPad));
    inner.Update(message, length);
    inner.Final(innerDigest);

    Sha256 outer;
    outer.Update(outerPad, sizeof(outerPad));
    outer.Update(innerDigest, sizeof(innerDigest));
    outer.Final(out);
}

/* -------------------------------------------------------------- base64 */

std::string Base64(const unsigned char* data, std::size_t length) {
    static const char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((length + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 2 < length) {
        const uint32_t value = (static_cast<uint32_t>(data[i]) << 16) |
                               (static_cast<uint32_t>(data[i + 1]) << 8) | data[i + 2];
        out.push_back(kAlphabet[(value >> 18) & 0x3f]);
        out.push_back(kAlphabet[(value >> 12) & 0x3f]);
        out.push_back(kAlphabet[(value >> 6) & 0x3f]);
        out.push_back(kAlphabet[value & 0x3f]);
        i += 3;
    }
    if (i < length) {
        uint32_t value = static_cast<uint32_t>(data[i]) << 16;
        if (i + 1 < length) value |= static_cast<uint32_t>(data[i + 1]) << 8;
        out.push_back(kAlphabet[(value >> 18) & 0x3f]);
        out.push_back(kAlphabet[(value >> 12) & 0x3f]);
        out.push_back(i + 1 < length ? kAlphabet[(value >> 6) & 0x3f] : '=');
        out.push_back('=');
    }
    return out;
}

/* ---------------------------------------------------- zlib stored blocks */

uint32_t Adler32(const std::string& data) {
    uint32_t a = 1;
    uint32_t b = 0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        a = (a + static_cast<unsigned char>(data[i])) % 65521u;
        b = (b + a) % 65521u;
    }
    return (b << 16) | a;
}

/**
 * Valid zlib stream using uncompressed (stored) deflate blocks. The server only needs a
 * standard inflate; compression ratio does not matter for a < 1 KB userSig JSON.
 */
std::string ZlibStore(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 32);
    out.push_back(static_cast<char>(0x78));  // CMF
    out.push_back(static_cast<char>(0x01));  // FLG (check bits valid for 0x7801)

    std::size_t offset = 0;
    do {
        const std::size_t chunk = (input.size() - offset < 65535) ? input.size() - offset : 65535;
        const bool final = (offset + chunk == input.size());
        out.push_back(static_cast<char>(final ? 0x01 : 0x00));  // BFINAL + BTYPE=00
        out.push_back(static_cast<char>(chunk & 0xff));
        out.push_back(static_cast<char>((chunk >> 8) & 0xff));
        const uint16_t inverse = static_cast<uint16_t>(~static_cast<uint16_t>(chunk));
        out.push_back(static_cast<char>(inverse & 0xff));
        out.push_back(static_cast<char>((inverse >> 8) & 0xff));
        out.append(input, offset, chunk);
        offset += chunk;
    } while (offset < input.size());

    const uint32_t checksum = Adler32(input);
    out.push_back(static_cast<char>((checksum >> 24) & 0xff));
    out.push_back(static_cast<char>((checksum >> 16) & 0xff));
    out.push_back(static_cast<char>((checksum >> 8) & 0xff));
    out.push_back(static_cast<char>(checksum & 0xff));
    return out;
}

std::string JsonEscape(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

}  // namespace

std::string Sign(int sdkAppId, const std::string& secretKey, const std::string& userId,
                 long long ttlSeconds, long long nowSeconds) {
    if (sdkAppId <= 0 || secretKey.empty() || userId.empty() || ttlSeconds <= 0) {
        return std::string();
    }
    if (nowSeconds <= 0) nowSeconds = static_cast<long long>(std::time(nullptr));

    const std::string content = "TLS.identifier:" + userId + "\n" +
                                "TLS.sdkappid:" + std::to_string(sdkAppId) + "\n" +
                                "TLS.time:" + std::to_string(nowSeconds) + "\n" +
                                "TLS.expire:" + std::to_string(ttlSeconds) + "\n";

    unsigned char signature[32];
    HmacSha256(secretKey, reinterpret_cast<const unsigned char*>(content.data()),
               content.size(), signature);
    const std::string signatureBase64 = Base64(signature, sizeof(signature));

    const std::string document =
        "{\"TLS.ver\":\"2.0\",\"TLS.identifier\":\"" + JsonEscape(userId) +
        "\",\"TLS.sdkappid\":" + std::to_string(sdkAppId) +
        ",\"TLS.expire\":" + std::to_string(ttlSeconds) +
        ",\"TLS.time\":" + std::to_string(nowSeconds) + ",\"TLS.sig\":\"" +
        signatureBase64 + "\"}\n";

    const std::string compressed = ZlibStore(document);
    std::string result = Base64(reinterpret_cast<const unsigned char*>(compressed.data()),
                                compressed.size());
    for (std::size_t i = 0; i < result.size(); ++i) {
        char& c = result[i];
        if (c == '+') c = '*';
        else if (c == '/') c = '-';
        else if (c == '=') c = '_';
    }
    return result;
}

}  // namespace usersig
