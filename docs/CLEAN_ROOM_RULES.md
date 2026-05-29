# Clean-Room Rules

This project must stay legally and technically separate from proprietary
material.

## Allowed

- Use public datasheets for ESP32-S3, camera, display, touch, battery charger,
  LED drivers, and sensors.
- Use observed product requirements as high-level requirements.
- Reimplement workflows with original code and original naming.
- Build a new protocol, new cloud API, new firmware, and new UI.
- Validate algorithms with your own measurement data.

## Not Allowed

- Copy proprietary firmware source or binaries into this project.
- Copy proprietary TypeScript/Native code into this project.
- Reuse vendor trademarks, product names, cloud domains, certificates, keys, or
  tokens.
- Implement a byte-for-byte compatible proprietary protocol unless counsel
  explicitly approves it.
- Ship for medical/IVD use without a new regulatory file and validation.

## Practical Rule

Engineers who write production code should work from requirements and
interfaces in this folder, not from original proprietary code. If a detail comes
from reverse engineering, rewrite it as a product requirement before
implementation.

