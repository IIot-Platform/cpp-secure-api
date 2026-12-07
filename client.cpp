#include "jwt.hpp"
#include <openssl/ssl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>

// Минимальный HTTPS-клиент: отправляет запрос, возвращает тело ответа.
std::string https_request(const std::string& host, int port,
                          const std::string& method, const std::string& path,
                          const std::string& body, const std::string& bearer)
{
    SSL_library_init();
    SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
    // В проде - проверка сертификата:
    // SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
    // SSL_CTX_load_verify_locations(ctx, "ca.crt", nullptr);
    SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr); // только для теста!

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &addr.sin_addr);
    connect(fd, (sockaddr*)&addr, sizeof(addr));

    SSL* ssl = SSL_new(ctx);
    SSL_set_fd(ssl, fd);
    SSL_connect(ssl);

    std::string req = method + " " + path + " HTTP/1.1\r\n"
    "Host: " + host + "\r\n"
    "Content-Type: application/json\r\n"
    "Content-Length: " + std::to_string(body.size()) + "\r\n";
    if (!bearer.empty()) req += "Authorization: Bearer " + bearer + "\r\n";
    req += "Connection: close\r\n\r\n" + body;

    SSL_write(ssl, req.data(), (int)req.size());

    std::string resp;
    char buf[4096];
    int n;
    while ((n = SSL_read(ssl, buf, sizeof(buf))) > 0)
        resp.append(buf, n);

    SSL_shutdown(ssl); SSL_free(ssl); close(fd);

    auto pos = resp.find("\r\n\r\n");
    return pos == std::string::npos ? resp : resp.substr(pos + 4);
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage: client <ip> <port> <login> [password from stdin]\n";
        return 1;
    }
    std::string ip = argv[1];
    int port = std::stoi(argv[2]);
    std::string login = argv[3];

    // Пароль - из stdin, а не из argv: не светится в ps и history
    std::string password;
    std::getline(std::cin, password);

    // 1) Логин - единственное место, где пароль идёт по сети (внутри TLS)
    json login_req = {{"login", login}, {"password", password}};
    std::string login_resp = https_request(ip, port, "POST", "/login",
                                            login_req.dump(), "");
    json lr = json::parse(login_resp);
    if (!lr.contains("token")) {
        std::cerr << "login failed: " << login_resp << "\n";
        return 2;
    }
    std::string token = lr["token"];

    // 2) Команда - только токен, пароля больше нет
    json cmd = {{"command", "preposition"}, {"args", {5, 2}}};
    std::string cmd_resp = https_request(ip, port, "POST", "/command",
                                        cmd.dump(), token);
    std::cout << "command: " << cmd_resp << "\n";

    // 3) Логаут - токен отзывается
    std::string lo = https_request(ip, port, "POST", "/logout", "{}", token);
    std::cout << "logout: " << lo << "\n";
    return 0;
}
