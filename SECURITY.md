# Security Policy

## Supported Versions

This is a **reference implementation** intended for educational and architectural purposes. It is not a production-ready framework.

| Version | Supported          |
| ------- | ------------------ |
| main    | :white_check_mark: |

## Reporting a Vulnerability

If you discover a security vulnerability in this reference implementation, we appreciate your responsible disclosure.

**Please do NOT open a public GitHub issue for security vulnerabilities.**

Instead, please report them via one of the following channels:

- **Email:** security@iiotplatform.io (replace with your actual email)
- **GitHub Private Vulnerability Reporting:** [Enable this feature in repo settings]

### What to include in your report:

- Description of the vulnerability
- Steps to reproduce (PoC code if possible)
- Potential impact
- Suggested fix (if any)

### What to expect:

- **Acknowledgment:** Within 48 hours
- **Initial assessment:** Within 7 days
- **Resolution timeline:** Depends on severity, typically 30 days for critical issues

## Security Considerations

This project demonstrates an **architectural pattern**. Before using any part of it in production, please review the [Production Roadmap](README.md#-production-roadmap) section in the README, which lists critical security hardening steps that are intentionally omitted from this reference implementation:

- Password hashing (bcrypt/Argon2id)
- Strict certificate verification
- Rate limiting
- Distributed token revocation
- Proper HTTP parsing (use Boost.Beast / Drogon)

## Cryptographic Dependencies

This project relies on:
- **OpenSSL** — for TLS 1.2+ and HMAC-SHA256
- **nlohmann/json** — for JSON parsing (header-only)

Always ensure you are using up-to-date versions of these dependencies and monitor their security advisories.

## Threat Model

This implementation addresses the following threats:

✅ Network eavesdropping (via TLS 1.2+)  
✅ Timing attacks on HMAC verification (via `CRYPTO_memcmp`)  
✅ Username enumeration (via uniform error responses)  
✅ Token replay after logout (via `jti` revocation list)  
✅ Password leakage via process arguments (via `stdin` input)

**Out of scope** (must be added for production):
- Protection against compromised servers
- Multi-factor authentication
- Hardware security modules (HSM) for key storage

