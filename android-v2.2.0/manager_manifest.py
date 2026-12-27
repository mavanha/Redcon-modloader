"""Add read access to the REDMOD Manager in a REDCON 2.2.0 binary manifest."""
import struct


def add_manager_access(xml: bytes) -> bytes:
    kind, header, size, count, styles, flags, start, _ = struct.unpack_from("<HH6I", xml, 8)
    if (kind, header, styles, flags) != (1, 28, 0, 0):
        raise ValueError("Expected the REDCON 2.2.0 UTF-16 manifest string pool")
    pool = xml[8:8 + size]
    strings = []
    offsets = list(struct.unpack_from(f"<{count}I", pool, header))
    for offset in offsets:
        pos = start + offset
        length = struct.unpack_from("<H", pool, pos)[0]
        strings.append(pool[pos + 2:pos + 2 + 2 * length].decode("utf-16le"))
    # Append only, keeping the original resource map and string indexes intact.
    data = bytearray(pool[start:])
    manager = "com.redcon.modloader.patcher"
    permission = manager + ".READ_FORTS"
    if permission in strings:
        return xml
    for value in (manager, permission, "uses-permission", "queries", "package"):
        if value not in strings:
            offsets.append(len(data))
            strings.append(value)
            data.extend(struct.pack("<H", len(value)) + (value + chr(0)).encode("utf-16le"))
    data.extend(bytes(-len(data) % 4))
    start = header + 4 * len(strings)
    result = bytearray(xml[:8])
    result.extend(struct.pack("<HH6I", 1, header, start + len(data), len(strings), 0, 0, start, 0))
    result.extend(struct.pack(f"<{len(strings)}I", *offsets))
    result.extend(data)

    def element(tag, value=None, children=b""):
        attrs = b""
        if value:
            idx = strings.index(value)
            attrs = struct.pack("<IIIHBBI", strings.index("http://schemas.android.com/apk/res/android"),
                                strings.index("name"), idx, 8, 0, 3, idx)
        node = (1, 0xffffffff, 0xffffffff, strings.index(tag))
        return (struct.pack("<HHI4I6H", 0x102, 16, 36 + len(attrs), *node,
                            20, 20, int(bool(attrs)), 0, 0, 0) + attrs + children +
                struct.pack("<HHI4I", 0x103, 16, 24, *node))

    pos = 8 + size
    declared = queried = False
    while pos < len(xml):
        chunk, _, length = struct.unpack_from("<HHI", xml, pos)
        if length < 8 or pos + length > len(xml):
            raise ValueError("Invalid manifest chunk")
        if chunk in (0x102, 0x103):
            tag = strings[struct.unpack_from("<I", xml, pos + 20)[0]]
            if chunk == 0x103 and tag == "queries":
                result.extend(element("package", manager))
                queried = True
            if chunk == 0x102 and tag == "application":
                result.extend(element("uses-permission", permission))
                if not queried:
                    result.extend(element("queries", children=element("package", manager)))
                declared = True
        result.extend(xml[pos:pos + length])
        pos += length
    if not declared:
        raise ValueError("No application in manifest")
    struct.pack_into("<I", result, 4, len(result))
    return bytes(result)
