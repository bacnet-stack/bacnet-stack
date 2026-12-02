# [BACnet-Arduino](https://github.com/your-username/BACnet-Arduino)

**BACnet-Arduino** is an Arduino library based on the open-source [bacnet-stack](https://github.com/bacnet-stack/bacnet-stack) project. It brings BACnet protocol support to Arduino-compatible platforms through hardware integration layers and C++ APIs.

## Overview

The goal of this project is to make the BACnet stack easier to use in Arduino projects without rewriting or replacing its core protocol implementation.

The original stack provides the BACnet protocol functionality, while BACnet-Arduino provides the platform-specific integration needed to run it within the Arduino ecosystem. This includes datalink integration, hardware abstraction, and C++ helpers that simplify application development.

The library aims to keep the upstream stack as close to its original implementation as possible, making future updates and alignment with upstream manageable.

## Features

- BACnet/IP (BIP) support, including Wi-Fi integration.
- BACnet MS/TP support.
- BACnet router support for connecting multiple datalinks.
- C++ wrappers for common BACnet objects and operations.
- Schedule object support with weekly schedules, exception schedules, and persistence helpers.
- Platform-specific integration for supported Arduino architectures.

## Supported Platforms

Currently tested on:

- **STM32** – including the Arduino Opta platform.
- **ESP32** – including ESP32-based development boards.

Support for additional Arduino-compatible boards depends on their available resources, such as Flash and RAM, as well as their peripheral capabilities and Arduino core compatibility.

## Installation

BACnet-Arduino can be obtained through any of the following methods:

- **Git repository:** [BACnet-Arduino](https://github.com/NitrofMtl/BACnet-Arduino)
- **Arduino Library Manager:** Search for `BACnet-Arduino`.
- **PlatformIO Library Manager:** Search for `BACnet-Arduino`.

## Project Repository

The source code, examples, installation instructions, and further documentation are available in the [BACnet-Arduino repository](https://github.com/NitrofMtl/BACnet-Arduino).

BACnet-Arduino is an independent Arduino port built on top of bacnet-stack. The upstream project remains the source of the BACnet protocol implementation.
