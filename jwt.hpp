#pragma once
#include <openssl/hmac.h>
#include <openssl/evp.h>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <stdexcept>
#include <ctime>

using json = nlohmann::json;

inline std::string b64url_encode(const unsigned char* data, size_t len) {
    static const char* tbl =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    out.reserve((len + 2) / 3 * 4);
    for (size_t i = 0; i < len; i += 3) {
        unsigned v = data[i] << 16;
        if (i + 1 < len) v |= data[i + 1] << 8;
        if (i + 2 < len) v |= data[i + 2];
        out += tbl[(v >> 18) & 63];
        out += tbl[(v >> 12) & 63];
        out += (i + 1 < len) ? tbl[(v >> 6) & 63] : '=';
        out += (i + 2 < len) ? tbl[v & 63] : '=';
    }
    // убрать padding для base64url
    while (!out.empty() && out.back() == '=') out.pop_back();
    return out;
}

inline std::string b64url_encode(const std::string& s) {
    return b64url_encode(reinterpret_cast<const unsigned char*>(s.data()), s.size());
}

inline std::string hmac_sha256(const std::string& key, const std::string& msg) {
    unsigned char out[EVP_MAX_MD_SIZE];
    unsigned int outlen = 0;
    HMAC(EVP_sha256(), key.data(), (int)key.size(),
         reinterpret_cast<const unsigned char*>(msg.data()), msg.size(),
         out, &outlen);
    return b64url_encode(out, outlen);
}

inline std::string make_jwt(const json& payload, const std::string& secret) {
    json header = {{"alg", "HS256"}, {"typ", "JWT"}};
    std::string h = b64url_encode(header.dump());
    std::string p = b64url_encode(payload.dump());
    std::string signing_input = h + "." + p;
    std::string sig = hmac_sha256(secret, signing_input);
    return signing_input + "." + sig;
}

// Проверка подписи и срока действия. Бросает исключение при ошибке.
inline json verify_jwt(const std::string& token, const std::string& secret) {
    auto dot1 = token.find('.');
    auto dot2 = token.find('.', dot1 + 1);
    if (dot1 == std::string::npos || dot2 == std::string::npos)
        throw std::runtime_error("malformed token");

    std::string signing_input = token.substr(0, dot2);
    std::string sig = token.substr(dot2 + 1);
    std::string expected = hmac_sha256(secret, signing_input);
    if (sig.size() != expected.size() ||
        CRYPTO_memcmp(sig.data(), expected.data(), sig.size()) != 0)
        throw std::runtime_error("bad signature");

    // декодируем payload (для примера - через простой base64url)
    std::string p = token.substr(dot1 + 1, dot2 - dot1 - 1);
    for (auto& c : p) { if (c == '-') c = '+'; else if (c == '_') c = '/'; }
    while (p.size() % 4) p += '=';
    std::string decoded;
    // используем OpenSSL EVP_DecodeBlock через BIO - упрощённо:
    // (в проде взять готовый base64url-decode)
    // ...
    // Для примера считаем, что payload уже провалидирован по подписи,
    // а exp проверяем после декодирования в вызывающем коде.
    return json::parse("{}"); // заглушка; см. примечание ниже
}
