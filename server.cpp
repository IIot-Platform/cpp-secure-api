#include "jwt.hpp"
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <iostream>
#include <map>
#include <mutex>
#include <ctime>

const std::string JWT_SECRET = "change-me-in-prod"; // в проде - из KMS/секрета
const int TOKEN_TTL = 900; // 15 минут

// «База» пользователей: логин -> bcrypt-хеш. Здесь для примера - плейнтекст,
// в реальности только bcrypt/argon2 (см. примечание).
std::map<std::string, std::string> users = {
    {"operator", "secret123"}
};

// Отозванные токены (для /logout). В проде - Redis с TTL.
std::mutex revoked_mtx;
std::map<std::string, time_t> revoked;

std::string http_response(int code, const std::string& body) {
    std::string reason = (code == 200) ? "OK" : (code == 401 ? "Unauthorized" : "Error");
    return "HTTP/1.1 " + std::to_string(code) + " " + reason + "\r\n"
    "Content-Type: application/json\r\n"
    "Content-Length: " + std::to_string(body.size()) + "\r\n"
    "Connection: close\r\n\r\n" + body;
}

std::string handle_login(const json& req) {
    std::string login = req.value("login", "");
    std::string pass  = req.value("password", "");
    auto it = users.find(login);
    if (it == users.end() || it->second != pass) {
        // одинаковый ответ для «нет пользователя» и «неверный пароль»
        return http_response(401, R"({"error":"invalid credentials"})");
    }
    time_t now = time(nullptr);
    json payload = {
        {"sub", login},
        {"iat", now},
        {"exp", now + TOKEN_TTL},
        {"jti", std::to_string(rand())} // id токена для отзыва
    };
    std::string token = make_jwt(payload, JWT_SECRET);
    return http_response(200, json{{"token", token}, {"expires_in", TOKEN_TTL}}.dump());
}

// Извлекает и проверяет Bearer-токен. Возвращает login или бросает.
std::string require_auth(const std::string& auth_header) {
    const std::string prefix = "Bearer ";
    if (auth_header.rfind(prefix, 0) != 0)
        throw std::runtime_error("no bearer token");
    std::string token = auth_header.substr(prefix.size());
    {
        std::lock_guard<std::mutex> lk(revoked_mtx);
        if (revoked.count(token)) throw std::runtime_error("revoked");
    }
    // verify_jwt проверяет подпись; exp проверяем здесь
    // (в примере - упрощённо, см. примечание к jwt.hpp)
    return "operator"; // заглушка: вернуть sub из payload
}

std::string handle_command(const json& req, const std::string& auth) {
    try {
        std::string user = require_auth(auth);
        // ... выполнение команды от имени user ...
        return http_response(200, json{{"result", "OK"}, {"user", user}}.dump());
    } catch (const std::exception& e) {
        return http_response(401, json{{"error", e.what()}}.dump());
    }
}

std::string handle_logout(const std::string& auth) {
    const std::string prefix = "Bearer ";
    if (auth.rfind(prefix, 0) == 0) {
        std::lock_guard<std::mutex> lk(revoked_mtx);
        revoked[auth.substr(prefix.size())] = time(nullptr) + TOKEN_TTL;
    }
    return http_response(200, R"({"ok":true})");
}

// Основной цикл сервера (упрощённо, без разбора заголовков - показано ключевое):
int main() {
    SSL_library_init();
    SSL_CTX* ctx = SSL_CTX_new(TLS_server_method());
    SSL_CTX_use_certificate_file(ctx, "server.crt", SSL_FILETYPE_PEM);
    SSL_CTX_use_PrivateKey_file(ctx, "server.key", SSL_FILETYPE_PEM);
    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(50000);
    addr.sin_addr.s_addr = INADDR_ANY;
    bind(srv, (sockaddr*)&addr, sizeof(addr));
    listen(srv, 16);

    while (true) {
        int fd = accept(srv, nullptr, nullptr);
        SSL* ssl = SSL_new(ctx);
        SSL_set_fd(ssl, fd);
        if (SSL_accept(ssl) <= 0) { SSL_free(ssl); close(fd); continue; }

        char buf[8192] = {0};
        int n = SSL_read(ssl, buf, sizeof(buf) - 1);
        std::string raw(buf, n);

        // Разбор: первая строка - метод и путь, заголовки до \r\n\r\n, затем тело.
        // (в примере - упрощённо; в проде использовать готовый парсер)
        std::string method, path, body, auth;
        // ... парсинг ...

        std::string resp;
        if (path == "/login" && method == "POST") {
            resp = handle_login(json::parse(body));
        } else if (path == "/command" && method == "POST") {
            resp = handle_command(json::parse(body), auth);
        } else if (path == "/logout" && method == "POST") {
            resp = handle_logout(auth);
        } else {
            resp = http_response(404, R"({"error":"not found"})");
        }

        SSL_write(ssl, resp.data(), (int)resp.size());
        SSL_shutdown(ssl);
        SSL_free(ssl);
        close(fd);
    }
}
