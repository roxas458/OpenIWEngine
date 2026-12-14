# OIWS v1 — internal resolved scene container

Experimental diagnostic format, not a game asset. All integers little-endian uint32. Header is 68 bytes: magic OIWS, version 1, then six values (world reference, surface-array reference, static-instance-array reference, instance count, lightmap-array reference, lightmap count), followed by nine block byte sizes. The remaining bytes are precisely those nine reconstructed blocks in block order. References are IW3 encoded block offsets plus one; no inline/insert fixups are processed from this container. Empty arrays use count zero. Static instance stride is 76 bytes in the targeted PC32 layout. Total file size is bounded to 128 MiB. The runtime validates references and normalizes the assembled mesh only after adding static instances. No original FastFile conversion tool is provided. Treat the format as unstable and do not distribute proprietary assets.

The synthetic scene test creates and reads a minimal OIWS fixture. It has not been executed in this release.

## OIWS v2

Version 2 extends the v1 header with two little-endian uint32 references at byte offsets 68 and 72: resolved clipMap and resolved MapEnts, respectively. The block payload therefore begins at byte 76. Zero references mean absent. The block lengths and all earlier fields are unchanged. The reader uses a shared render normalization for collision triangles and generic start metadata. It fails on invalid explicit references, and v1 remains supported. OIWS is still a diagnostic format; no general retail conversion tool exists.
