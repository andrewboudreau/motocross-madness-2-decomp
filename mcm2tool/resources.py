"""Win32 resources in a PE image: the resource tree, icon files and `.rsrc` comparison.

Read-only and standard-library only, so the input-free tests run anywhere. The
game build uses it to rebuild the icon file its resource script names from the
user's own game copy (the icon is never committed) and to compare the linked
`.rsrc` section with retail's.
"""
from __future__ import annotations

from dataclasses import dataclass
import struct
from typing import Mapping

from .pe import PEImage, Section

RT_ICON = 3
RT_GROUP_ICON = 14
RT_VERSION = 16
IDI_APPLICATION = 32512  # WINUSER.RH; Main.cpp registers its window class with it

DIRECTORY = struct.Struct('<IIHHHH')      # IMAGE_RESOURCE_DIRECTORY
DIRECTORY_ENTRY = struct.Struct('<II')    # IMAGE_RESOURCE_DIRECTORY_ENTRY
DATA_ENTRY = struct.Struct('<IIII')       # IMAGE_RESOURCE_DATA_ENTRY
ICON_HEADER = struct.Struct('<HHH')       # ICONDIR and GRPICONDIR
GROUP_ENTRY = struct.Struct('<BBBBHHIH')  # GRPICONDIRENTRY (pack 2): ..., nID
FILE_ENTRY = struct.Struct('<BBBBHHII')   # ICONDIRENTRY: ..., dwImageOffset


class ResourceError(ValueError):
    pass


@dataclass(frozen=True)
class Directory:
    """One IMAGE_RESOURCE_DIRECTORY: where it is, its path and its header fields."""
    offset: int
    path: tuple
    characteristics: int
    timestamp: int
    major_version: int
    minor_version: int
    named_entries: int
    id_entries: int


@dataclass(frozen=True)
class DataEntry:
    """One leaf, path (type, name, language): where its record is and what it points at."""
    path: tuple
    entry_offset: int
    rva: int
    size: int
    codepage: int
    reserved: int


@dataclass(frozen=True)
class ResourceTree:
    section: Section
    data: bytes                          # the whole section, zero-filled past its file data
    directories: list[Directory]
    entries: list[DataEntry]
    regions: list[tuple[int, int, str]]  # (offset, length, label) of each referenced piece

    def find(self, kind: int, name: int | str, language: int | None = None) -> DataEntry:
        for entry in self.entries:
            if entry.path[:2] == (kind, name) and language in (None, entry.path[2]):
                return entry
        raise ResourceError(f'no resource of type {kind} named {name!r}'
                            + ('' if language is None else f' in language {language}'))

    def content(self, entry: DataEntry) -> bytes:
        start = entry.rva - self.section.virtual_address
        if start < 0 or start + entry.size > len(self.data):
            raise ResourceError(f'resource {entry.path} lies outside its section')
        return self.data[start:start + entry.size]


def _label(path: tuple) -> str:
    return '/'.join(str(part) if isinstance(part, int) else f'"{part}"' for part in path) or 'root'


def read_tree(pe: PEImage) -> ResourceTree:
    """Parse the resource directory of ``pe`` (data directory 2)."""
    if len(pe.directories) < 3 or not pe.directories[2][0]:
        raise ResourceError('the image has no resource directory')
    rva = pe.directories[2][0]
    section = pe.section_for_rva(rva)
    if section is None or section.virtual_address != rva:
        raise ResourceError('the resource directory does not start a section')
    size = max(section.virtual_size, section.raw_size)
    raw = pe.data[section.raw_offset:section.raw_offset + min(section.raw_size, size)]
    data = raw + bytes(size - len(raw))
    directories: list[Directory] = []
    entries: list[DataEntry] = []
    regions: list[tuple[int, int, str]] = []

    def name_at(offset: int) -> str:
        if offset + 2 > len(data):
            raise ResourceError(f'resource name at {offset:#x} lies outside the section')
        length = struct.unpack_from('<H', data, offset)[0]
        text = data[offset + 2:offset + 2 + 2 * length].decode('utf-16le')
        regions.append((offset, 2 + 2 * length, f'name "{text}"'))
        return text

    def walk(offset: int, path: tuple) -> None:
        if len(path) > 2 or offset + DIRECTORY.size > len(data):
            raise ResourceError(f'bad resource directory at {offset:#x}')
        fields = DIRECTORY.unpack_from(data, offset)
        count = fields[4] + fields[5]
        directories.append(Directory(offset, path, *fields))
        regions.append((offset, DIRECTORY.size + DIRECTORY_ENTRY.size * count,
                        f'directory {_label(path)}'))
        for index in range(count):
            name, target = DIRECTORY_ENTRY.unpack_from(
                data, offset + DIRECTORY.size + DIRECTORY_ENTRY.size * index)
            key = name_at(name & 0x7fffffff) if name & 0x80000000 else name
            if target & 0x80000000:
                walk(target & 0x7fffffff, path + (key,))
                continue
            if len(path) != 2 or target + DATA_ENTRY.size > len(data):
                raise ResourceError(f'bad resource data entry at {target:#x}')
            leaf = DataEntry(path + (key,), target, *DATA_ENTRY.unpack_from(data, target))
            entries.append(leaf)
            regions.append((target, DATA_ENTRY.size, f'data entry {_label(leaf.path)}'))
            regions.append((leaf.rva - section.virtual_address, leaf.size,
                            f'data {_label(leaf.path)}'))

    walk(0, ())
    return ResourceTree(section, data, directories, entries, sorted(regions))


def group_icon_ids(group: bytes) -> list[int]:
    """The RT_ICON ids an RT_GROUP_ICON lists, in its order; checks the GRPICONDIR."""
    if len(group) < ICON_HEADER.size:
        raise ResourceError('icon group too short')
    reserved, kind, count = ICON_HEADER.unpack_from(group)
    if reserved != 0 or kind != 1 or count == 0:
        raise ResourceError('not an icon group (GRPICONDIR reserved 0, type 1, entries)')
    if len(group) != ICON_HEADER.size + GROUP_ENTRY.size * count:
        raise ResourceError(f'an icon group of {len(group)} bytes does not hold {count} entries')
    return [GROUP_ENTRY.unpack_from(group, ICON_HEADER.size + GROUP_ENTRY.size * index)[-1]
            for index in range(count)]


def assemble_ico(group: bytes, images: Mapping[int, bytes]) -> bytes:
    """Rebuild an ``.ico`` file from an RT_GROUP_ICON and its RT_ICON images.

    Each GRPICONDIRENTRY is the file's ICONDIRENTRY with the image's resource
    id in place of its file offset. The images follow the directory in group
    order, so RC reads them back as the same RT_ICON and RT_GROUP_ICON data.
    """
    ids = group_icon_ids(group)
    directory, payload = bytearray(), bytearray()
    offset = ICON_HEADER.size + FILE_ENTRY.size * len(ids)
    for index, ident in enumerate(ids):
        *fields, size, _ = GROUP_ENTRY.unpack_from(group, ICON_HEADER.size + GROUP_ENTRY.size * index)
        image = images.get(ident)
        if image is None:
            raise ResourceError(f'the icon group names image {ident}, which is missing')
        if len(image) != size:
            raise ResourceError(f'icon image {ident} has {len(image)} bytes; the group says {size}')
        directory += FILE_ENTRY.pack(*fields, size, offset + len(payload))
        payload += image
    return ICON_HEADER.pack(0, 1, len(ids)) + bytes(directory) + bytes(payload)


def icon_file(tree: ResourceTree, group_id: int = IDI_APPLICATION) -> bytes:
    """The ``.ico`` file behind icon group ``group_id``: images in the group's language."""
    group = tree.find(RT_GROUP_ICON, group_id)
    data = tree.content(group)
    language = group.path[2]
    return assemble_ico(data, {ident: tree.content(tree.find(RT_ICON, ident, language))
                               for ident in group_icon_ids(data)})


def _relative(tree: ResourceTree) -> bytearray:
    """The section's bytes with each data entry's RVA made relative to the section."""
    data = bytearray(tree.data)
    for entry in tree.entries:
        struct.pack_into('<I', data, entry.entry_offset,
                         (entry.rva - tree.section.virtual_address) & 0xffffffff)
    return data


def _region(tree: ResourceTree, offset: int) -> str:
    for start, length, label in tree.regions:
        if start <= offset < start + length:
            return label
    return 'padding' if offset < tree.section.virtual_size else 'file alignment'


def _summary(tree: ResourceTree) -> dict:
    section = tree.section
    return {'name': section.name, 'rva': section.virtual_address,
            'virtual_size': section.virtual_size, 'raw_size': section.raw_size,
            'characteristics': section.characteristics}


def compare_trees(built: ResourceTree, retail: ResourceTree) -> dict:
    """Byte comparison of two `.rsrc` sections, file alignment included.

    Data entries hold RVAs, which move with the section. ``equal_bytes``
    compares the sections with those RVAs taken relative to each section, so
    a section placed at another address still compares equal when its
    contents and layout do; ``raw_equal_bytes`` compares them as linked.
    Each differing run is named after the retail piece it falls in.
    """
    length = max(len(built.data), len(retail.data))

    def padded(data) -> bytes:
        return bytes(data) + bytes(length - len(data))

    left, right = padded(_relative(built)), padded(_relative(retail))
    raw_equal = sum(a == b for a, b in zip(padded(built.data), padded(retail.data)))
    differences: list[dict] = []
    for offset in range(length):
        if left[offset] == right[offset]:
            continue
        region = _region(retail, offset)
        if differences and differences[-1]['end'] == offset and differences[-1]['region'] == region:
            differences[-1]['end'] = offset + 1
        else:
            differences.append({'start': offset, 'end': offset + 1, 'region': region})

    def layout(tree: ResourceTree) -> list:
        return [(d.path, d.offset, d.characteristics, d.timestamp, d.major_version,
                 d.minor_version, d.named_entries, d.id_entries) for d in tree.directories]

    def leaves(tree: ResourceTree) -> list:
        return [(e.path, e.entry_offset, e.rva - tree.section.virtual_address, e.size,
                 e.codepage, e.reserved) for e in tree.entries]

    return {
        'built': _summary(built), 'retail': _summary(retail),
        'same_rva': built.section.virtual_address == retail.section.virtual_address,
        'same_size': (built.section.virtual_size, built.section.raw_size)
                     == (retail.section.virtual_size, retail.section.raw_size),
        'same_directories': layout(built) == layout(retail),
        'same_entries': leaves(built) == leaves(retail),
        'compared_bytes': length,
        'equal_bytes': length - sum(d['end'] - d['start'] for d in differences),
        'raw_equal_bytes': raw_equal,
        'differences': differences,
    }


def compare_images(built: PEImage, retail: PEImage) -> dict:
    """Compare the `.rsrc` sections of two images, with their resource directory sizes."""
    result = compare_trees(read_tree(built), read_tree(retail))
    result['built']['directory_size'] = built.directories[2][1]
    result['retail']['directory_size'] = retail.directories[2][1]
    return result


def describe(result: dict) -> list[str]:
    """Readable lines for a comparison result."""
    built, retail = result['built'], result['retail']
    lines = [f".rsrc {result['equal_bytes']}/{result['compared_bytes']} bytes equal to retail "
             f"with data RVAs taken relative to the section ({result['raw_equal_bytes']} as linked)",
             f"  retail rva {retail['rva']:#x} vsize {retail['virtual_size']:#x} raw {retail['raw_size']:#x}",
             f"  built  rva {built['rva']:#x} vsize {built['virtual_size']:#x} raw {built['raw_size']:#x}",
             f"  directories {'equal' if result['same_directories'] else 'differ'}, "
             f"data entries {'equal' if result['same_entries'] else 'differ'}"]
    for difference in result['differences'][:40]:
        lines.append(f"  differ {difference['start']:#06x}..{difference['end']:#06x} "
                     f"in {difference['region']}")
    return lines
