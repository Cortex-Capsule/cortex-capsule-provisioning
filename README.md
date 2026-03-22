# Cortex Capsule Provisioning

Reusable ESP32 provisioning library for Cortex Capsule devices.

## What it provides

- captive portal for first-time Wi-Fi setup
- Cortex Capsule branded setup page
- `/ccp/pair` device authentication flow
- app callbacks for NVS persistence and status display
- embedded Cortex Capsule logo and red theme

## Folder layout

```text
src/
  CortexCapsuleProvisioning.h
  CortexCapsuleProvisioning.cpp
  CortexCapsuleLogo.h
examples/
  basic-provisioning/
```

## Intended extraction

This folder is ready to become its own repository.
Recommended repo name: `cortex-capsule-provisioning`.

## Public API

See `src/CortexCapsuleProvisioning.h`.

## Integration model

The host firmware provides callbacks for:

- saving Wi-Fi credentials
- saving `device_id` and `device_token`
- clearing persistent storage
- updating local display/status text

## Notes

- current HTML is optimized for captive portal setup on phones
- current auth flow targets `POST /ccp/pair`
- current branding defaults to Cortex Capsule red