# VHT discovery and association

The primary-channel fixture enables VHT capabilities on an infrastructure AP and STA. The STA scans actively. At the receiving MAC, the test checks a Probe Request with VHT Capabilities and checks the Probe Response and successful Association Response for both VHT elements. It serializes and decodes each observed body and checks its length.

The parent sends a Probe Request without VHT Capabilities, which fails the first assertion. The module fixture exercises asymmetric MCS maps, reassociation and disassociation. The selector unit fixture exercises optional rate ceilings and HT fallback.
