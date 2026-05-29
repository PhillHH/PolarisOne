# Phoenix IVD Reader — Cybersecurity File

**Standards:** IMDRF/N60:2020 + FDA 524B + IEC 81001-5-1:2021.
**Status:** Template / skeleton.

## 1. Threat Model

### 1.1 Assets to protect

| Asset | Sensitivity |
|---|---|
| Patient measurement results | High (clinical data) |
| Calibration coefficients | High (result integrity) |
| Audit log | High (forensic + IVDR compliance) |
| Firmware images | Critical (device behavior) |
| Wi-Fi credentials | Medium (privacy) |
| MQTT broker credentials | Medium (data transport) |
| Manufacturer signing key | Critical (do not leave manufacturing) |

### 1.2 Attacker capabilities considered

| Capability | Considered |
|---|---|
| Physical access to device | Yes |
| USB host adversary | Yes |
| BLE proximity adversary | Yes |
| Wi-Fi MITM (compromised network) | Yes |
| Cloud broker compromise | Yes |
| Supply-chain modification | Partial (secure boot mitigates) |
| Side-channel attacks on signing key | Out of scope (key never on device) |

## 2. Controls

| Control | Mechanism |
|---|---|
| Secure boot | ESP32-S3 efuse-locked bootloader hash |
| Firmware signature verification | `phx_sig_verify` ECDSA-P256 on manifest |
| Encrypted flash | ESP32-S3 flash encryption (per device key) |
| Anti-rollback | OTA manifest `secure_version` + efuse counter |
| TLS to cloud | `mqtts://` URL + mbedTLS validation |
| Wi-Fi WPA2/3 | enforced via `wifi_config_t.threshold.authmode` |
| Audit log integrity | NVS CRC32 per blob |
| Wi-Fi credentials storage | encrypted NVS partition |
| MQTT credentials storage | encrypted NVS partition |
| Display image transfer | DXIM framing + SHA-256 verify |
| BLE provisioning window | time-limited (5 min default) |
| BLE pairing | optional 6-digit PIN per session |
| Default deny | command handlers reject unknown methods |

## 3. SBOM + Vulnerability Management

- See `SBOM.md` for component inventory.
- Weekly NVD + Espressif advisory monitoring.
- CVE response SLA:
  - Critical: 14 days
  - High: 30 days
  - Medium: 90 days
  - Low: next scheduled release

## 4. Update + Patch Strategy

- Phoenix uses dual-bank OTA with rollback on boot failure.
- Updates are signed and verified before any partition write.
- Customers are notified via cloud dashboard at least 30 days before
  end-of-support for any firmware version (except security updates,
  which are pushed immediately).

## 5. Incident Response

1. Security event detected via:
   - Field complaint
   - SIEM alert on cloud
   - Audit log review
2. Severity triage within 24 hours.
3. Customer notification within 72 hours if customer data may be
   affected (per GDPR Article 33).
4. Vigilance report to competent authorities per IVDR Article 87.
5. Root-cause analysis + corrective action within 30 days.
6. Public security advisory once patch is available.

## 6. Cryptographic Controls

- **Hash:** SHA-256 (mbedTLS) for OTA component integrity.
- **Signature:** ECDSA-P256 (mbedTLS, P-256 r||s) for manifest
  authentication. Ed25519 planned via libsodium.
- **TLS:** mbedTLS v3, TLS 1.2 minimum, prefer TLS 1.3.
- **Random:** ESP32-S3 hardware RNG via `esp_random`.

## 7. Key Lifecycle

- Manufacturer signing key generated in HSM at factory.
- Public key shipped in firmware build + verified against efuse hash
  at boot.
- Key rotation: scheduled every 5 years or on compromise.
- Compromised-key response: emergency OTA with new signing key
  embedded.

## 8. Privacy + Data Protection

- Patient data is **not** persisted on the reader long-term.
- Cloud transmission is opt-in per device deployment.
- All cloud-bound data is pseudonymized at the reader (no PII).
- GDPR DPA available on request.

## 9. Open items

- [ ] Formal threat model document per STRIDE
- [ ] Penetration test report (external, pre-release)
- [ ] BLE provisioning protocol review
- [ ] OTA pipeline end-to-end signature test
