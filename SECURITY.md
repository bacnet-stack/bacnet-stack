# Security Policy

## Supported Versions

The following versions of the BACnet Stack C library are
currently being supported with security updates in this branch:

| Version | Supported          |
| ------- | ------------------ |
| 1.7.x   | :white_check_mark: |

## Coordinated Vulnerability Disclosure

Vulnerabilites are disclosed to [CVE](https://www.cve.org/)
or [GHSA](https://github.com/bacnet-stack/bacnet-stack/security/advisories)
and a record is created to identify, define, and catalog publicly disclosed
cybersecurity vulnerabilities.

Stack buffer overflow in Send_Write_Property_Request_Address with several long values
[GHSA-62g7-7gcm-p698](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-62g7-7gcm-p698).
Patched versions: 1.7.1
Pull Request: [#1681](https://github.com/bacnet-stack/bacnet-stack/pull/1681).

File object: writing Description re-targets the backing file, enabling unauthenticated file read and overwrite
[GHSA-4f7g-5xv3-h2h5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4f7g-5xv3-h2h5).
Patched versions: 1.7.1
Pull Request: [#1676](https://github.com/bacnet-stack/bacnet-stack/pull/1676).

Channel and Timer objects: chains created with CreateObject recurse once per object, so one WriteProperty exhausts the stack
[GHSA-fc5w-9j6g-g5w9](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-fc5w-9j6g-g5w9).
Patched versions: 1.7.1
Pull Request: [#1679](https://github.com/bacnet-stack/bacnet-stack/pull/1679).

Router: broadcast messages are never freed when no port is eligible, leaking memory on single-port or degraded topologies
[GHSA-v4f4-v592-gg8x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-v4f4-v592-gg8x).
Patched versions: 1.7.1
Pull Request: [#1673](https://github.com/bacnet-stack/bacnet-stack/pull/1673).

BACnet/IPv6 BBMD: VMAC table has no size limit or ageing, so spoofed Forwarded-NPDUs grow it and slow every datagram
[GHSA-2x5j-rvc7-864h](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2x5j-rvc7-864h).
Patched versions: 1.7.1
Pull Request: [#1677](https://github.com/bacnet-stack/bacnet-stack/pull/1677).

Uncontrolled recursion through a chain of Timer objects leads to remote stack overflow (incomplete fix for CVE-2026-49341)
[GHSA-5q3g-6rxp-9crx](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-5q3g-6rxp-9crx).
Patched versions: 1.7.1
Pull Request: [#1674](https://github.com/bacnet-stack/bacnet-stack/pull/1674).

BACnet/SC: NULL pointer dereference crashes a hub or node on a malformed first message
[GHSA-xgh8-vq3f-3jrf](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-xgh8-vq3f-3jrf).
Patched versions: 1.7.1
Pull Request: [#1675](https://github.com/bacnet-stack/bacnet-stack/pull/1675).

RAMFS record replace over-allocates by one byte per AtomicWriteFile, exposing uninitialized heap memory and growing the file without bound
[GHSA-ffxr-qj4m-7v9w](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-ffxr-qj4m-7v9w).
Patched versions: 1.7.1
Pull Request: [#1672](https://github.com/bacnet-stack/bacnet-stack/pull/1672).

[CVE-2026-144204](https://www.cve.org/CVERecord?id=CVE-2026-144204) -
Authentication Bypass by Spoofing and Insufficient Control of Network Message Volume (Network Amplification) and Improper Verification of Source of a Communication Channel in bacnet-stack
[GHSA-2jpr-mx8m-93qv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2jpr-mx8m-93qv).
Patched versions: 1.7.1
Pull Request: [#1669](https://github.com/bacnet-stack/bacnet-stack/pull/1669).

Unbounded recursion through chained Channel objects allows unauthenticated stack exhaustion (incomplete fix for CVE-2026-47217)
[GHSA-vg99-m2wc-mrfw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-vg99-m2wc-mrfw).
Patched versions: 1.7.1
Pull Request: [#1670](https://github.com/bacnet-stack/bacnet-stack/pull/1670).

BACnet/SC: initiator accepts a Connect-Accept whose VMAC differs from the requested VMAC
[GHSA-q58j-9jgm-rhrm](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-q58j-9jgm-rhrm).
Patched versions: 1.7.1
Pull Request: [#1667](https://github.com/bacnet-stack/bacnet-stack/pull/1667).

BACnet/SC: stale VMAC and timer retained when an address-resolution entry is evicted
[GHSA-82wf-6rvq-9238](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-82wf-6rvq-9238).
Patched versions: 1.7.1
Pull Request: [#1666](https://github.com/bacnet-stack/bacnet-stack/pull/1666).

Unauthenticated CreateObject has no object limit (remote heap and CPU exhaustion)
[GHSA-hmmh-jmv8-vxv8](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-hmmh-jmv8-vxv8).
Patched versions: 1.7.1
Pull Request: [#1663](https://github.com/bacnet-stack/bacnet-stack/pull/1663).

BACnet/SC: NULL node switch dereference in Address-Resolution-ACK handling
[GHSA-m3gr-4v24-7vw6](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-m3gr-4v24-7vw6).
Patched versions: 1.7.1
Pull Request: [#1665](https://github.com/bacnet-stack/bacnet-stack/pull/1665).

apps/router route-table reply overflows a fixed 128-byte heap buffer
[GHSA-j9h4-9vcx-6hm5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-j9h4-9vcx-6hm5).
Patched versions: 1.7.1
Pull Request: [#1649](https://github.com/bacnet-stack/bacnet-stack/pull/1649).

Unauthenticated File_Size write can synchronously exhaust the server filesystem
[GHSA-v7gr-pjhv-q2x7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-v7gr-pjhv-q2x7).
Patched versions: 1.7.1
Pull Request: [#1647](https://github.com/bacnet-stack/bacnet-stack/pull/1647).

Channel cross-reference bypasses the CVE-2026-47217 recursion fix
[GHSA-8r7m-c5xq-9x4r](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8r7m-c5xq-9x4r).
Patched versions: 1.7.1
Pull Request: [#1646](https://github.com/bacnet-stack/bacnet-stack/pull/1646).

lighting_command_decode() operation range check tests the wrong variable (CWE-20 validation bypass)
[GHSA-47fg-45rx-54vg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-47fg-45rx-54vg).
Patched versions: 1.7.1
Pull Request: [#1645](https://github.com/bacnet-stack/bacnet-stack/pull/1645).

Stack out-of-bounds write in string_splite() serving SC Accept-URIs properties
[GHSA-wff2-29hg-qgrg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-wff2-29hg-qgrg).
Patched versions: 1.7.1
Pull Request: [#1642](https://github.com/bacnet-stack/bacnet-stack/pull/1642).

bacnet-stack Schedule Exception_Schedule Encoding Buffer Underflow Write
[GHSA-vgg6-6hmj-qq82](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-vgg6-6hmj-qq82).
Patched versions: 1.7.1
Pull Request: [#1634](https://github.com/bacnet-stack/bacnet-stack/pull/1634),
[#1635](https://github.com/bacnet-stack/bacnet-stack/pull/1635).

BACnet Stack GetAlarmSummary max-APDU underflow allows out-of-bounds write to Handler_Transmit_Buffer
[GHSA-683x-vc37-h9gw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-683x-vc37-h9gw).
Patched versions: 1.7.1
Pull Request: [#1633](https://github.com/bacnet-stack/bacnet-stack/pull/1633).

bacnet-stack Schedule CalendarReference stack buffer overflow
[GHSA-5fw6-46h7-mj4x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-5fw6-46h7-mj4x).
Patched versions: 1.7.1
Pull Request: [#1632](https://github.com/bacnet-stack/bacnet-stack/pull/1632).

bacnet-stack Life Safety Zone backup encoder stack-based buffer overflow
[GHSA-gffw-6gc4-vcp7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gffw-6gc4-vcp7).
Patched versions: 1.7.1
Pull Request: [#1631](https://github.com/bacnet-stack/bacnet-stack/pull/1631).

Unauthenticated heap out-of-bounds read in reference router NPDU handler (process_network_message)
[GHSA-x5jw-xxvc-4m9v](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-x5jw-xxvc-4m9v).
Patched versions: 1.7.1
Pull Request: [#1630](https://github.com/bacnet-stack/bacnet-stack/pull/1630).

Out-of-bounds Read and Numeric Truncation Error and Incorrect Comparison in bacnet-stack
[GHSA-2gf2-xmf5-63w5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2gf2-xmf5-63w5).
Patched versions: 1.7.1
Pull Request: [#1599](https://github.com/bacnet-stack/bacnet-stack/pull/1599).

Command object: Action list resize causes a heap use-after-free write
[GHSA-f23j-5f4w-cxhj](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-f23j-5f4w-cxhj).
Patched versions: 1.7.0-rc2
Pull Request: [#1461](https://github.com/bacnet-stack/bacnet-stack/pull/1461).

## Reporting a Vulnerability

Privately discuss, fix, and publish information about security
vulnerabilities in this library using Github Security Advisories:
https://github.com/bacnet-stack/bacnet-stack/security/advisories/new

Alternatively, vulnerabilities can be reported using "issues" at Github.
https://github.com/bacnet-stack/bacnet-stack/issues
