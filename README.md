# cpp-secure-api

> Reference implementation of a secure REST API authentication pattern in C++17.  
> TLS 1.2+ · JWT (HMAC-SHA256) · Timing-attack resistant · Explicit token revocation.

[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![OpenSSL](https://img.shields.io/badge/OpenSSL-1.1.1%2B-green.svg)](https://www.openssl.org/)
[![License](https://img.shields.io/badge/license-MIT-lightgrey.svg)](LICENSE)
[![Architectural Pattern](https://img.shields.io/badge/Type-Architectural%20Pattern-purple.svg)](https://iiotplatform.io/architecture/secure-cpp-api)

---

## What is this?

This is a **minimal, self-contained, production-inspired** implementation of a secure authentication flow for C++ backends and IIoT gateways. It demonstrates the **Token-Based Authentication with Defense in Depth** pattern: a client logs in **once** over TLS and then operates exclusively with a short-lived JWT bearer token.

**Three endpoints. One goal: stop sending passwords on every request.**

| Endpoint  | Purpose                                  |
| :-------- | :--------------------------------------- |
| `/login`  | Exchange credentials for a JWT (TLS only)|
| `/command`| Execute an action using a bearer token   |
| `/logout` | Explicitly revoke a token via `jti`      |

> ⚠️ **This is a reference implementation, not a production framework.**  
> For real-world use, replace the hand-rolled HTTP parser with [Boost.Beast](https://www.boost.org/doc/libs/release/libs/beast/), [Drogon](https://github.com/drogonframework/drogon), or [cpp-httplib](https://github.com/yhirose/cpp-httplib), and use [jwt-cpp](https://github.com/Thalhammer/jwt-cpp) instead of the minimal `jwt.hpp`.

---

## Security features

This project closes the most common authentication mistakes:

| # | Vulnerability | Mitigation in this repo |
|:-:| :--- | :--- |
| 1 | Passwords sent on every request | Password travels **only once** inside `/login` over TLS |
| 2 | Timing attacks on HMAC comparison | `CRYPTO_memcmp` for constant-time signature verification |
| 3 | Username enumeration oracle | Identical `401 invalid credentials` for unknown user and wrong password |
| 4 | Token cannot be revoked | `jti` claim + in-memory revocation list (Redis in production) |
| 5 | Password leaks via `argv` / `ps` | Client reads password from `stdin`, not command-line arguments |
| 6 | Weak TLS versions | `SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION)` |
| 7 | Accidental logging of secrets | Subsequent requests contain only a bearer token, not credentials |

---

## Architecture

```mermaid
sequenceDiagram
    participant C as Client
    participant S as TLS Server
    participant R as Revocation Store

    C->>S: POST /login {login, password}
    Note over C,S: Inside TLS 1.2+ tunnel
    S-->>C: 200 OK {token: JWT, expires_in: 900}

    C->>S: POST /command {Bearer JWT}
    S->>R: Check jti in revocation list
    S->>S: Verify HMAC-SHA256 (CRYPTO_memcmp)
    S-->>C: 200 OK {result}

    C->>S: POST /logout {Bearer JWT}
    S->>R: Add jti to revocation list (TTL = 900s)
    S-->>C: 200 OK
```

## Project structure

```text
.
├── server.cpp     # TLS server with /login, /command, /logout
├── client.cpp     # Client: login once, then use bearer token
├── jwt.hpp        # Minimal HMAC-SHA256 JWT (sign / verify)
├── server.crt     # Self-signed certificate (generate with script below)
├── server.key     # Private key
└── README.md
```

## Requirements

- **C++17** compiler (GCC 7+, Clang 5+, MSVC 19.14+)
- **OpenSSL** 1.1.1 or newer (libssl-dev on Debian/Ubuntu)
- **CMake** 3.14+ (recommended) or plain g++
- **nlohmann/json** - will be fetched automatically via CMake FetchContent if not installed system-wide
- Install dependencies (Ubuntu/Debian)

```dash
sudo apt update
sudo apt install -y build-essential cmake libssl-dev nlohmann-json3-dev
```

## Build & Run

**1. Generate a self-signed certificate (for testing only)**

```bash
openssl req -x509 -newkey rsa:2048 -nodes \
  -keyout server.key -out server.crt -days 365 \
  -subj "/CN=localhost"
```

**2. Build**

```bash
mkdir build && cd build
cmake ..
cmake --build .
```

Or directly with g++:

```bash
g++ -std=c++17 -O2 server.cpp -o server -lssl -lcrypto
g++ -std=c++17 -O2 client.cpp -o client -lssl -lcrypto
```

**3. Run the server**

```bash
./server
# Listening on 0.0.0.0:50000 (TLS)
```

**4. Run the client**

```bash
# Password is read from stdin (NOT from argv — see OpSec note below)
echo "secret123" | ./client 127.0.0.1 50000 operator
```

Expected output:

```bash
command: {"result":"OK","user":"operator"}
logout: {"ok":true}
```

## Verify it works - and see the attack surface

Run tcpdump while the client is operating:

```bash
sudo tcpdump -i any -A port 50000
```

You will see **only encrypted TLS records** - no plaintext passwords, no commands, no tokens. Compare this with an unencrypted protocol where !@-123456!@ would be visible in plain text on the first packet.

-----

## Testing the security properties

| Test | How | Expected result |
| :--- | :--- | :--- |
| **Wrong password** | `echo "wrong" \| ./client 127.0.0.1 50000 operator` | `401 {"error":"invalid credentials"}` |
| **Unknown user** | `echo "x" \| ./client 127.0.0.1 50000 ghost` | `401 {"error":"invalid credentials"}` (same response — no oracle) |
| **Revoked token** | Call `/logout`, then reuse the token on `/command` | `401 {"error":"revoked"}` |
| **Tampered token** | Change one character of the JWT | `401 {"error":"bad signature"}` |
| **Password in ps** | Run client and check `ps aux` | Password is **not** visible in process arguments |

Production roadmap

Before deploying this pattern to production, add the following layers:

* bcrypt / Argon2id for password storage (currently plaintext for clarity)
* Full base64url decode of JWT payload (or switch to jwt-cpp)
* Strict exp validation inside verify_jwt
* Client-side certificate verification (SSL_VERIFY_PEER + pinned CA)
* Rate limiting on /login (e.g., 5 attempts per minute per IP)
* Refresh tokens for long-lived sessions (short access + long refresh)
* Distributed revocation store (Redis with SETEX and TTL = token lifetime)
* Replace hand-rolled HTTP with Boost.Beast / Drogon / cpp-httplib
* Structured logging with secret masking (never log Authorization header or /login body)

## Further reading

* Full architectural breakdown (with trade-offs and IIoT context): iiotplatform.io - [Secure C++ API pattern](https://iiotplatform.io/architecture/design_pattern-secure-cpp-api)
* OWASP Authentication Cheat Sheet
* RFC 7519 - JSON Web Token (JWT)
* NCSC guidance on authentication


## Contributing

This is a reference implementtion. If you spot a security issue, a missing edge case, or want to contribute a production-grade variant (e.g., on Drogon with Redis-backed revocation), **pull requests and issues are welcome**.

## License

MIT © 2026. See LICENSE for details

<p align="center">
 <sub>Built with for engineers who care about doing security right — not just doing it.</sub>
</p>
