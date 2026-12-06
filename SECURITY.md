# Security Policy

## Supported Versions

The following versions of the BACnet Stack C library are
currently being supported with security updates.

| Version | Supported          |
| ------- | ------------------ |
| 1.8.x   | :white_check_mark: |
| 1.7.x   | :white_check_mark: |
| 1.6.x   | :white_check_mark: |
| 1.5.x   | :x:                | |
| 1.4.x   | :white_check_mark: |
| 1.3.x   | :x:                |
| 1.2.x   | :x:                |
| 1.1.x   | :x:                |
| 1.0.x   | :x:                |
| 0.9.x   | :x:                |
| 0.8.x   | :x:                |
| 0.7.x   | :x:                |
| < 0.6.x | :x:                |

## Coordinated Vulnerability Disclosure

Vulnerabilites are disclosed to [CVE](https://www.cve.org/)
or [GHSA](https://github.com/bacnet-stack/bacnet-stack/security/advisories)
and a record is created to identify, define, and catalog publicly disclosed
cybersecurity vulnerabilities.

Stack buffer overflow in Send_Write_Property_Request_Address with several long values
[GHSA-62g7-7gcm-p698](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-62g7-7gcm-p698)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1681](https://github.com/bacnet-stack/bacnet-stack/pull/1681).

Channel and Timer objects: chains created with CreateObject recurse once per object, so one WriteProperty exhausts the stack
[GHSA-fc5w-9j6g-g5w9](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-fc5w-9j6g-g5w9)
Patched versions: 1.7.1, 1.8.0
Pull Request: [#1679](https://github.com/bacnet-stack/bacnet-stack/pull/1679).

BACnet/IPv6 BBMD: VMAC table has no size limit or ageing, so spoofed Forwarded-NPDUs grow it and slow every datagram
[GHSA-2x5j-rvc7-864h](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2x5j-rvc7-864h)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1677](https://github.com/bacnet-stack/bacnet-stack/pull/1677).

File object: writing Description re-targets the backing file, enabling unauthenticated file read and overwrite
[GHSA-4f7g-5xv3-h2h5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4f7g-5xv3-h2h5)
Patched versions: 1.7.1, 1.8.0
Pull Request: [#1676](https://github.com/bacnet-stack/bacnet-stack/pull/1676).

BACnet/SC: NULL pointer dereference crashes a hub or node on a malformed first message
[GHSA-xgh8-vq3f-3jrf](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-xgh8-vq3f-3jrf)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1675](https://github.com/bacnet-stack/bacnet-stack/pull/1675).

Uncontrolled recursion through a chain of Timer objects leads to remote stack overflow (incomplete fix for CVE-2026-49341)
[GHSA-5q3g-6rxp-9crx](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-5q3g-6rxp-9crx)
Patched versions: 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1674](https://github.com/bacnet-stack/bacnet-stack/pull/1674).

Router: broadcast messages are never freed when no port is eligible, leaking memory on single-port or degraded topologies
[GHSA-v4f4-v592-gg8x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-v4f4-v592-gg8x)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1673](https://github.com/bacnet-stack/bacnet-stack/pull/1673).

RAMFS record replace over-allocates by one byte per AtomicWriteFile, exposing uninitialized heap memory and growing the file without bound
[GHSA-ffxr-qj4m-7v9w](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-ffxr-qj4m-7v9w)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1672](https://github.com/bacnet-stack/bacnet-stack/pull/1672).

Unbounded recursion through chained Channel objects allows unauthenticated stack exhaustion (incomplete fix for CVE-2026-47217)
[GHSA-vg99-m2wc-mrfw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-vg99-m2wc-mrfw)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1670](https://github.com/bacnet-stack/bacnet-stack/pull/1670).

[CVE-2026-144204](https://www.cve.org/CVERecord?id=CVE-2026-144204) -
Authentication Bypass by Spoofing and Insufficient Control of Network Message Volume (Network Amplification) and Improper Verification of Source of a Communication Channel in bacnet-stack
[GHSA-2jpr-mx8m-93qv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2jpr-mx8m-93qv)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1669](https://github.com/bacnet-stack/bacnet-stack/pull/1669).

BACnet/SC: initiator accepts a Connect-Accept whose VMAC differs from the requested VMAC
[GHSA-q58j-9jgm-rhrm](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-q58j-9jgm-rhrm)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1667](https://github.com/bacnet-stack/bacnet-stack/pull/1667).

BACnet/SC: stale VMAC and timer retained when an address-resolution entry is evicted
[GHSA-82wf-6rvq-9238](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-82wf-6rvq-9238)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1666](https://github.com/bacnet-stack/bacnet-stack/pull/1666).

BACnet/SC: NULL node switch dereference in Address-Resolution-ACK handling
[GHSA-m3gr-4v24-7vw6](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-m3gr-4v24-7vw6)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1665](https://github.com/bacnet-stack/bacnet-stack/pull/1665).

Unauthenticated CreateObject has no object limit (remote heap and CPU exhaustion)
[GHSA-hmmh-jmv8-vxv8](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-hmmh-jmv8-vxv8)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1663](https://github.com/bacnet-stack/bacnet-stack/pull/1663).

apps/router route-table reply overflows a fixed 128-byte heap buffer
[GHSA-j9h4-9vcx-6hm5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-j9h4-9vcx-6hm5)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1649](https://github.com/bacnet-stack/bacnet-stack/pull/1649).

Unauthenticated File_Size write can synchronously exhaust the server filesystem
[GHSA-v7gr-pjhv-q2x7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-v7gr-pjhv-q2x7)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1647](https://github.com/bacnet-stack/bacnet-stack/pull/1647).

Channel cross-reference bypasses the CVE-2026-47217 recursion fix
[GHSA-8r7m-c5xq-9x4r](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8r7m-c5xq-9x4r)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1646](https://github.com/bacnet-stack/bacnet-stack/pull/1646).

lighting_command_decode() operation range check tests the wrong variable (CWE-20 validation bypass)
[GHSA-47fg-45rx-54vg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-47fg-45rx-54vg)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1645](https://github.com/bacnet-stack/bacnet-stack/pull/1645).

Stack out-of-bounds write in string_splite() serving SC Accept-URIs properties
[GHSA-wff2-29hg-qgrg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-wff2-29hg-qgrg)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1642](https://github.com/bacnet-stack/bacnet-stack/pull/1642).

bacnet-stack Schedule Exception_Schedule Encoding Buffer Underflow Write
[GHSA-vgg6-6hmj-qq82](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-vgg6-6hmj-qq82)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1634](https://github.com/bacnet-stack/bacnet-stack/pull/1634),
[#1635](https://github.com/bacnet-stack/bacnet-stack/pull/1635).

BACnet Stack GetAlarmSummary max-APDU underflow allows out-of-bounds write to Handler_Transmit_Buffer
[GHSA-683x-vc37-h9gw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-683x-vc37-h9gw)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1633](https://github.com/bacnet-stack/bacnet-stack/pull/1633).

bacnet-stack Schedule CalendarReference stack buffer overflow
[GHSA-5fw6-46h7-mj4x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-5fw6-46h7-mj4x)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1632](https://github.com/bacnet-stack/bacnet-stack/pull/1632).

bacnet-stack Life Safety Zone backup encoder stack-based buffer overflow
[GHSA-gffw-6gc4-vcp7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gffw-6gc4-vcp7)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1631](https://github.com/bacnet-stack/bacnet-stack/pull/1631).

Unauthenticated heap out-of-bounds read in reference router NPDU handler (process_network_message)
[GHSA-x5jw-xxvc-4m9v](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-x5jw-xxvc-4m9v)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1630](https://github.com/bacnet-stack/bacnet-stack/pull/1630).

Out-of-bounds Read and Numeric Truncation Error and Incorrect Comparison in bacnet-stack
[GHSA-2gf2-xmf5-63w5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2gf2-xmf5-63w5)
Patched versions: 1.4.8, 1.6.3, 1.7.1, 1.8.0
Pull Request: [#1599](https://github.com/bacnet-stack/bacnet-stack/pull/1599).

Pre-Auth Infinite Loop and OOB Read/Write via Negative Decode Length in Calendar_Write_Property()
[GHSA-cr23-59mg-h2rc](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-cr23-59mg-h2rc)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1595](https://github.com/bacnet-stack/bacnet-stack/pull/1595).

BACnet confirmed response source is not bound to the pending TSM transaction
[GHSA-m3mw-mwm8-g846](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-m3mw-mwm8-g846)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1573](https://github.com/bacnet-stack/bacnet-stack/pull/1573).

Out-of-bounds read in bacnet_timer_value_decode via unsigned length underflow (Timer State_Change_Values)
[GHSA-gp2v-g6xp-3vj7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gp2v-g6xp-3vj7)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1569](https://github.com/bacnet-stack/bacnet-stack/pull/1569).

Out-of-bounds read in bacnet_ltrim: skip loop never stops at the terminating NUL (reached via WeeklySchedule ASCII parser)
[GHSA-85x2-2p8v-rjhm](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-85x2-2p8v-rjhm)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1568](https://github.com/bacnet-stack/bacnet-stack/pull/1568).

BACnet/SC (Linux port): sc-hub example accepts ReinitializeDevice with default password
[GHSA-r8wc-8mcp-hjfc](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-r8wc-8mcp-hjfc)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1567](https://github.com/bacnet-stack/bacnet-stack/pull/1567).

BACnet State_Text array resize can exhaust CPU and heap remotely
[GHSA-gh4p-3vmc-6mqw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gh4p-3vmc-6mqw)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1518](https://github.com/bacnet-stack/bacnet-stack/pull/1518).

BACnet Schedule list WriteProperty can enter a zero-progress CPU loop
[GHSA-9g5v-8wwr-pr5g](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-9g5v-8wwr-pr5g)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1535](https://github.com/bacnet-stack/bacnet-stack/pull/1535).

Off-by-one out-of-bounds read in router-mstp NPDU handler
[GHSA-wgjm-9rv6-ph6j](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-wgjm-9rv6-ph6j)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1534](https://github.com/bacnet-stack/bacnet-stack/pull/1534).

Stack buffer overflow in bacnet_constructed_value_decode() via Timer object WriteProperty (build-flag-gated)
[GHSA-6272-3rw9-xr2j](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-6272-3rw9-xr2j)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1510](https://github.com/bacnet-stack/bacnet-stack/pull/1510).

BACnet/SC hub: unauthenticated peer acceptance and unbound identity claims enable node preemption and fabricated device data
[GHSA-gv5j-fc8m-6gj7](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gv5j-fc8m-6gj7)
Patched versions: 1.4.7, 1.5.3, 1.6.2, 1.7.0
Pull Request: [#1503](https://github.com/bacnet-stack/bacnet-stack/pull/1503).

Signed Integer Overflow in bacnet_enclosed_data_length() Leads to Heap Memory Corruption
[GHSA-g68j-34rj-cmhv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-g68j-34rj-cmhv)
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1468](https://github.com/bacnet-stack/bacnet-stack/pull/1468).

Deprecated Decoder Out-of-Bounds Read (BN-05)
[GHSA-f96q-cj8v-939q](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-f96q-cj8v-939q)
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1470](https://github.com/bacnet-stack/bacnet-stack/pull/1470).

BVLC Header Encoder Out-of-Bounds Write (BN-06)
[GHSA-3q5x-2r73-c55v](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-3q5x-2r73-c55v)
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1467](https://github.com/bacnet-stack/bacnet-stack/pull/1467).

Integer Overflow in Tag Counter leads to Heap Buffer Overflow (BN-01)
[GHSA-g2r7-4c8g-qx5p](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-g2r7-4c8g-qx5p)
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1466](https://github.com/bacnet-stack/bacnet-stack/pull/1466).

Command object: Action list resize causes a heap use-after-free write
[GHSA-f23j-5f4w-cxhj](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-f23j-5f4w-cxhj).
Patched versions: 1.7.0-rc2
Pull Request: [#1461](https://github.com/bacnet-stack/bacnet-stack/pull/1461).

Cross-peer disclosure caused by a BVLC length mismatch
[GHSA-rxvq-3mhq-474x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-rxvq-3mhq-474x).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1451](https://github.com/bacnet-stack/bacnet-stack/pull/1451).

Silent decode failure in bacnet_octet_string_decode() due to discarded return value - oversized octet strings reported as successfully decoded
[GHSA-9qx8-hr5x-r35c](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-9qx8-hr5x-r35c).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1440](https://github.com/bacnet-stack/bacnet-stack/pull/1440).

AtomicWriteFile access-method mismatch leading to RAMFS heap OOB read
[GHSA-gv7j-28x8-cr37](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gv7j-28x8-cr37).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1439](https://github.com/bacnet-stack/bacnet-stack/pull/1439).

Router route-table Tx_Buffer overflow
[GHSA-gj7v-fwjp-7x8q](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gj7v-fwjp-7x8q).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1438](https://github.com/bacnet-stack/bacnet-stack/pull/1438).

[CVE-2026-104204](https://www.cve.org/CVERecord?id=CVE-2026-104204) -
Structured View subordinate-list[0] WriteProperty allows unbounded synchronous resize and remote unauthenticated DoS
[GHSA-hg85-pmm3-jfcf](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-hg85-pmm3-jfcf).
Patched versions: 1.6.1, 1.7.0
Pull Request: [#1437](https://github.com/bacnet-stack/bacnet-stack/pull/1437).

[CVE-2026-102612](https://www.cve.org/CVERecord?id=CVE-2026-102612) -
BACnet/SC hub never requires a client cert, so any host joins the mesh unauthenticated
[GHSA-92q2-p4vr-fvmp](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-92q2-p4vr-fvmp).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1436](https://github.com/bacnet-stack/bacnet-stack/pull/1436).

[CVE-2026-97692](https://www.cve.org/CVERecord?id=CVE-2026-97692) -
Trailing MORE bit on the last BACnet/SC header option walks the option list past the end of the message, causing a pre-auth out-of-bounds read escalating to an out-of-bounds write into global memory
[GHSA-gr74-333w-7wg8](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-gr74-333w-7wg8).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1435](https://github.com/bacnet-stack/bacnet-stack/pull/1435).

[CVE-2026-102537](https://www.cve.org/CVERecord?id=CVE-2026-102537) -
bacnet-stack BACnet/SC node always accepts a self-signed hub cert, so an attacker can MITM it
[GHSA-jgm4-2wg9-jwfg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-jgm4-2wg9-jwfg).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1434](https://github.com/bacnet-stack/bacnet-stack/pull/1434).

[CVE-2026-100403](https://www.cve.org/CVERecord?id=CVE-2026-100403) -
BACnet/SC hub grows its WebSocket reassembly buffer without limit, so a peer can exhaust its memory
[GHSA-4vgv-v5ph-rmxr](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4vgv-v5ph-rmxr).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1433](https://github.com/bacnet-stack/bacnet-stack/pull/1433).

[CVE-2026-82414](https://www.cve.org/CVERecord?id=CVE-2026-82414) -
MS/TP COBS decode overflow
[GHSA-8456-m9x4-j6mc](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8456-m9x4-j6mc).
Patched versions: 1.4.6, 1.5.2, 1.6.1, 1.7.0
Pull Request: [#1425](https://github.com/bacnet-stack/bacnet-stack/pull/1425).

[CVE-2026-62972](https://www.cve.org/CVERecord?id=CVE-2026-62972) -
Out-of-bounds read in lighting_command_decode (full APDU size passed to nested tag decoders)
[GHSA-9hq3-w3pc-8385](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-9hq3-w3pc-8385).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1412](https://github.com/bacnet-stack/bacnet-stack/pull/1412).

[CVE-2026-62977](https://www.cve.org/CVERecord?id=CVE-2026-62977) -
WriteProperty(File_Size) can bypass read-only protection and expose uninitialized RAMFS tail bytes through AtomicReadFile
[GHSA-mwj7-2v5r-v934](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-mwj7-2v5r-v934).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1411](https://github.com/bacnet-stack/bacnet-stack/pull/1411).

[CVE-2026-62975](https://www.cve.org/CVERecord?id=CVE-2026-62975) -
Replacing a RAMFS record with a shorter one via AtomicWriteFile(record-access) can trigger a heap out-of-bounds read
[GHSA-cf8g-hp9m-9fvv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-cf8g-hp9m-9fvv).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1408](https://github.com/bacnet-stack/bacnet-stack/pull/1408).

[CVE-2026-62976](https://www.cve.org/CVERecord?id=CVE-2026-62976) -
Consecutive AtomicWriteFile(record-access) appends can trigger a heap out-of-bounds read in the RAMFS file backend
[GHSA-32jj-x86x-w98w](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-32jj-x86x-w98w).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1408](https://github.com/bacnet-stack/bacnet-stack/pull/1408).

[CVE-2026-62974](https://www.cve.org/CVERecord?id=CVE-2026-62974) -
Remote unauthenticated DoS in Life_Safety_Zone PROP_ZONE_MEMBERS WriteProperty parsing
[GHSA-2c8x-f46r-8phh](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2c8x-f46r-8phh).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1410](https://github.com/bacnet-stack/bacnet-stack/pull/1410).

[CVE-2026-62973](https://www.cve.org/CVERecord?id=CVE-2026-62973) -
Remote Global-Buffer-Overflow Read in readpropm via Malformed ReadPropertyMultiple-ACK
[GHSA-3xxw-jfwm-rq9c](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-3xxw-jfwm-rq9c).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1395](https://github.com/bacnet-stack/bacnet-stack/pull/1395).

[CVE-2026-58498](https://www.cve.org/CVERecord?id=CVE-2026-58498) -
Remote global-buffer-overflow in apps/router-ipv6/main.c routed APDU forwarding path
[GHSA-4p4w-m434-jrhj](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4p4w-m434-jrhj).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1392](https://github.com/bacnet-stack/bacnet-stack/pull/1392).

[CVE-2026-58265](https://www.cve.org/CVERecord?id=CVE-2026-58265) -
Out-of-bounds read in BACnet/SC proprietary header-option decode (bvlc_sc_decode_proprietary_option)
[GHSA-j66x-fr38-r7m5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-j66x-fr38-r7m5).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1396](https://github.com/bacnet-stack/bacnet-stack/pull/1396).

[CVE-2026-64675](https://www.cve.org/CVERecord?id=CVE-2026-64675) -
Pre-auth OOB read in xy_color_decode (BACnetXYColor) via WriteGroup/WriteProperty
[GHSA-mmg6-p4pr-cj6h](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-mmg6-p4pr-cj6h).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1386](https://github.com/bacnet-stack/bacnet-stack/pull/1386),
[#1387](https://github.com/bacnet-stack/bacnet-stack/pull/1387).

[CVE-2026-52790](https://www.cve.org/CVERecord?id=CVE-2026-52790) -
bacnet_device.c stack-use-after-return in writable Device string properties
[GHSA-jr7p-rm2x-739x](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-jr7p-rm2x-739x).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1375](https://github.com/bacnet-stack/bacnet-stack/pull/1375).

[CVE-2026-52789](https://www.cve.org/CVERecord?id=CVE-2026-52789) -
Denial of Service (Infinite Loop) in handler_read_property_multiple via malformed RPM requests.
[GHSA-4rf9-4vgq-5gcw](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4rf9-4vgq-5gcw).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1374](https://github.com/bacnet-stack/bacnet-stack/pull/1374).

[CVE-2026-52788](https://www.cve.org/CVERecord?id=CVE-2026-52788) -
Buffer overflows in bsc_node_parse_urls() (BACnet/SC Address Resolution ACK URL parser).
[GHSA-rf83-3rr5-v4mj](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-rf83-3rr5-v4mj).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1365](https://github.com/bacnet-stack/bacnet-stack/pull/1365).

[CVE-2026-52786](https://www.cve.org/CVERecord?id=CVE-2026-52786) -
apps/epics: malicious ReadPropertyMultiple-ACK with excessive properties causes global-buffer-overflow in ProcessRPMData().
[GHSA-c4q6-7827-mfg6](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-c4q6-7827-mfg6).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1366](https://github.com/bacnet-stack/bacnet-stack/pull/1366),
[#1409](https://github.com/bacnet-stack/bacnet-stack/pull/1409).

[CVE-2026-52787](https://www.cve.org/CVERecord?id=CVE-2026-52787) -
Global APDU transmit buffer out-of-bounds write in device.address-binding response encoding via address_list_encode()
[GHSA-4fgg-fghm-jm43](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-4fgg-fghm-jm43).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1363](https://github.com/bacnet-stack/bacnet-stack/pull/1363).

[CVE-2026-49990](https://www.cve.org/CVERecord?id=CVE-2026-49990) -
AtomicReadFile/AtomicWriteFile stream fileStartPosition validation flaw causes out-of-bounds read/write in RAM file backends.
[GHSA-8759-hx7g-94qx](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8759-hx7g-94qx).
Patched versions: 1.4.5, 1.5.1, 1.6.0
Pull Request: [#1362](https://github.com/bacnet-stack/bacnet-stack/pull/1362).

[CVE-2026-47710](https://www.cve.org/CVERecord?id=CVE-2026-47710) -
Loop reference to long Structured View description causes stack-buffer-overflow.
[GHSA-2xm5-gjpc-9m6q](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2xm5-gjpc-9m6q).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1355](https://github.com/bacnet-stack/bacnet-stack/pull/1355).

[CVE-2026-47711](https://www.cve.org/CVERecord?id=CVE-2026-47711) -
Stack buffer overflow in Loop internal ReadProperty path via Life_Safety_Zone accepted-modes property.
[GHSA-vrpm-9gm2-x552](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-vrpm-9gm2-x552).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1354](https://github.com/bacnet-stack/bacnet-stack/pull/1354),
[#1355](https://github.com/bacnet-stack/bacnet-stack/pull/1355).

[CVE-2026-47259](https://www.cve.org/CVERecord?id=CVE-2026-47259) -
Stack-based buffer overflow in Notification Class RemoveListElement recipient-list decoding.
[GHSA-9w9m-w7w5-rrv3](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-9w9m-w7w5-rrv3).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1353](https://github.com/bacnet-stack/bacnet-stack/pull/1353).

[CVE-2026-47258](https://www.cve.org/CVERecord?id=CVE-2026-47258) -
Stack-based buffer overflow in Notification Class AddListElement recipient-list decoding.
[GHSA-rjmv-3mcm-r83j](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-rjmv-3mcm-r83j).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1353](https://github.com/bacnet-stack/bacnet-stack/pull/1353).

[CVE-2026-47257](https://www.cve.org/CVERecord?id=CVE-2026-47257) -
ReinitializeDevice ENDRESTORE can delete existing objects on an empty restore file and still return success.
[GHSA-x6pp-3pf3-f87r](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-x6pp-3pf3-f87r).
Patched versions: 1.5.1, 1.6.0
Pull Request: [#1352](https://github.com/bacnet-stack/bacnet-stack/pull/1352).

[CVE-2026-49341](https://www.cve.org/CVERecord?id=CVE-2026-49341) -
Uncontrolled recursion in Timer object writeback path leads to remote server stack overflow.
[GHSA-7r8r-2rj2-5wvr](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-7r8r-2rj2-5wvr).
Patched versions: 1.5.1, 1.6.0
Pull Request: [#1347](https://github.com/bacnet-stack/bacnet-stack/pull/1347)

[CVE-2026-47217](https://www.cve.org/CVERecord?id=CVE-2026-47217) -
Channel member self-reference causes uncontrolled recursion and stack overflow in default BACnet/IP server.
[GHSA-wjw5-q9g6-2764](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-wjw5-q9g6-2764).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1345](https://github.com/bacnet-stack/bacnet-stack/pull/1345).

[CVE-2026-46677](https://www.cve.org/CVERecord?id=CVE-2026-46677) -
Client-Side Out-of-Bounds Read in AtomicReadFile-ACK Record-Access Handling via RecordCount / fileData[] Mismatch.
[GHSA-rv5h-cxwq-q3mh](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-rv5h-cxwq-q3mh).
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1344](https://github.com/bacnet-stack/bacnet-stack/pull/1344).

[CVE-2026-46676](https://www.cve.org/CVERecord?id=CVE-2026-46676) -
Uninitialized Value Use in AtomicReadFile-ACK Record-Access Encoder Causes Response Corruption and Conditional Information Disclosure
[GHSA-2fwp-32cj-g3x4](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-2fwp-32cj-g3x4)
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1344](https://github.com/bacnet-stack/bacnet-stack/pull/1344).

[CVE-2026-46674](https://www.cve.org/CVERecord?id=CVE-2026-46674) -
Out-of-Bounds Read in AtomicWriteFile Record Decoder via Unbounded returnedRecordCount
[GHSA-8384-pwhh-cxjh](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8384-pwhh-cxjh)
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1344](https://github.com/bacnet-stack/bacnet-stack/pull/1344).

[CVE-2026-45341](https://www.cve.org/CVERecord?id=CVE-2026-45341) -
WriteProperty to Structured View subordinate-list causes NULL pointer dereference
[GHSA-fv2r-c2m2-7qhh](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-fv2r-c2m2-7qhh)
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1321](https://github.com/bacnet-stack/bacnet-stack/pull/1321).

[CVE-2026-45265](https://www.cve.org/CVERecord?id=CVE-2026-45265) -
Atomic-Read-File RecordCount Stack-Based Out-of-Bounds Write
[GHSA-v3gx-mwrp-xvh5](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-v3gx-mwrp-xvh5)
Patched versions: 1.4.4, 1.5.1, 1.6.0
Pull Request: [#1340](https://github.com/bacnet-stack/bacnet-stack/pull/1340).

[CVE-2026-40279](https://www.cve.org/CVERecord?id=CVE-2026-40279) -
Undefined-behavior signed left shift in `decode_signed32()`
[GHSA-326g-j95f-gmxv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-326g-j95f-gmxv)
Patched versions: 1.5.0, 1.4.3
Pull Request: [#1300](https://github.com/bacnet-stack/bacnet-stack/pull/1300)

[CVE-2026-41503](https://www.cve.org/CVERecord?id=CVE-2026-41503) -
Out-of-Bounds Read in ReadPropertyMultiple Property Decoder via Deprecated Tag Parser
[GHSA-5w2v-mwqj-pr2c](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-5w2v-mwqj-pr2c)
Patched versions: 1.5.0, 1.4.3
Pull Request:
[#1244](https://github.com/bacnet-stack/bacnet-stack/pull/1244)

[CVE-2026-41502](https://www.cve.org/CVERecord?id=CVE-2026-41502) -
Off-by-One Out-of-Bounds Read in ReadPropertyMultiple Object ID Decoder
[GHSA-7545-3fpx-4xw3](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-7545-3fpx-4xw3)
Patched versions: 1.5.0, 1.4.3
Pull Request:
[#1244](https://github.com/bacnet-stack/bacnet-stack/pull/1244)

[CVE-2026-41475](https://www.cve.org/CVERecord?id=CVE-2026-41475) -
Out-of-Bounds Read in WritePropertyMultiple Decoder via Deprecated Tag Parser
[GHSA-cvv4-v3g6-4jmv](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-cvv4-v3g6-4jmv)
Patched versions: 1.5.0, 1.4.3
Pull Request:
[#1244](https://github.com/bacnet-stack/bacnet-stack/pull/1244)

[CVE-2026-26264](https://www.cve.org/CVERecord?id=CVE-2026-26264) -
WriteProperty decoding length underflow leads to OOB read and crash
[GHSA-phjh-v45p-gmjj](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-phjh-v45p-gmjj)
Patched versions: 1.5.0, 1.4.3
Pull Request:
[#1231](https://github.com/bacnet-stack/bacnet-stack/pull/1231)

[CVE-2026-21870](https://www.cve.org/CVERecord?id=CVE-2026-21870) -
Off-by-one Stack-based Buffer Overflow in tokenizer_string
[GHSA-pc83-wp6w-93mx](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-pc83-wp6w-93mx)
Patched versions: 1.5.0, 1.4.3
Pull Request:
[#1196](https://github.com/bacnet-stack/bacnet-stack/pull/1196)

[CVE-2026-21878](https://www.cve.org/CVERecord?id=CVE-2026-21878) -
Improper Limitation of a Pathname to a Restricted Directory
[GHSA-p8rx-c26w-545j](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-p8rx-c26w-545j)
Patched versions: 1.5.0
Pull Request:
[#1197](https://github.com/bacnet-stack/bacnet-stack/pull/1197)

[CVE-2025-66624](https://www.cve.org/CVERecord?id=CVE-2025-66624) -
BACnet-stack MS/TP reply matcher OOB read
[GHSA-8wgw-5h6x-qgqg](https://github.com/bacnet-stack/bacnet-stack/security/advisories/GHSA-8wgw-5h6x-qgqg)
Patched versions: 1.5.0
Pull Request:
[#1178](https://github.com/bacnet-stack/bacnet-stack/pull/1178)

[CVE-2023-38341](https://www.cve.org/CVERecord?id=CVE-2023-38341) -
Multiple out-of-bounds accesses in bacerror code paths
[#81](https://sourceforge.net/p/bacnet/bugs/81/)

[CVE-2023-38340](https://www.cve.org/CVERecord?id=CVE-2023-38340) -
Out of bounds accesses in bacnet_npdu_decode
[#80](https://sourceforge.net/p/bacnet/bugs/80/)

[CVE-2023-38339](https://www.cve.org/CVERecord?id=CVE-2023-38339) -
Out of bounds jump in h_apdu.c:apdu_handler
[#79](https://sourceforge.net/p/bacnet/bugs/79/)

[CVE-2019-12480](https://www.cve.org/CVERecord?id=CVE-2019-12480) -
Invalid read in bacserv when decoding alarm tags
[#62](https://sourceforge.net/p/bacnet/bugs/62/)

[CVE-2018-10238](https://www.cve.org/CVERecord?id=CVE-2018-10238) -
Segmentation fault leading to denial of service
[#61](https://sourceforge.net/p/bacnet/bugs/61/)

## Reporting a Vulnerability

Privately discuss, fix, and publish information about security
vulnerabilities in this library using Github Security Advisories:
https://github.com/bacnet-stack/bacnet-stack/security/advisories/new

Alternatively, vulnerabilities can be reported using "issues" at Github.
https://github.com/bacnet-stack/bacnet-stack/issues
