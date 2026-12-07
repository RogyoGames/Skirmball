"""Losslessly share repeated SVG subtrees in an editable sheet of named frames."""
from collections import Counter
from copy import deepcopy
import math
import re
from xml.etree import ElementTree as ET
from .sprite_image import SVG_NAMESPACE

ET.register_namespace("", SVG_NAMESPACE)
ET.register_namespace("xlink", "http://www.w3.org/1999/xlink")
TAG = "{" + SVG_NAMESPACE + "}"


def sheet(frames):
    """Accept (frame id, SpriteImage) pairs; return ordinary standalone SVG bytes."""
    drawings = []
    for index, (identifier, image) in enumerate(frames):
        if image.vector is None:
            raise ValueError("A vector sheet only consumes SVG drawings")
        drawing = deepcopy(image.vector)
        # Scope existing local references before combining independent SVG documents.
        renamed = {node.get("id"): f"f{index}-{node.get('id')}" for node in drawing.iter() if node.get("id")}
        for node in drawing.iter():
            node.tail = None
            if node.text is not None and not node.text.strip():
                node.text = None
            for name, value in list(node.attrib.items()):
                if name.startswith("{http://www.inkscape.org/") or name == "version":
                    del node.attrib[name]
                elif name == "id":
                    node.set(name, renamed[value])
                elif name.rsplit("}", 1)[-1] == "href":
                    node.set(name, "#" + renamed[value[1:]])
                elif "url(" in value:
                    node.set(name, re.sub(r"url\(\s*['\"]?#([^)'\" ]+)['\"]?\s*\)",
                        lambda match: "url(#" + renamed[match[1]] + ")", value))
                elif name in ("opacity", "fill-opacity", "stroke-opacity") and value in ("1", "1.0"):
                    # Opacity itself is not inherited; fill/stroke opacity can be.
                    if name == "opacity":
                        del node.attrib[name]
        drawings.append((identifier, drawing, image.size))
    definitions = ET.Element(TAG + "defs")
    geometries = Counter(node.get("d") for _, drawing, _ in drawings for node in drawing.iter() if node.tag == TAG + "path")
    geometry_ids = {}
    for _, drawing, _ in drawings:
        for parent in list(drawing.iter()):
            for index, node in enumerate(list(parent)):
                data = node.get("d")
                if node.tag != TAG + "path" or geometries[data] < 2 or len(data) < 100:
                    continue
                if data not in geometry_ids:
                    name = "p" + str(len(geometry_ids))
                    geometry_ids[data] = name
                    definitions.append(ET.Element(TAG + "path", {"id": name, "d": data}))
                replacement = ET.Element(TAG + "use", {k: v for k, v in node.attrib.items() if k != "d"})
                replacement.set("href", "#" + geometry_ids[data])
                parent.remove(node)
                parent.insert(index, replacement)
    counts = Counter()
    def key(node):
        local = ET.Element(node.tag, {k: v for k, v in node.attrib.items() if k != "transform"})
        local.text = node.text
        local.extend(node)
        return ET.tostring(local, encoding="utf-8")
    for _, drawing, _ in drawings:
        for node in drawing.iter():
            if node.tag in (TAG + "path", TAG + "g", TAG + "use") and not any(child.get("id") for child in node.iter()):
                counts[key(node)] += 1
    reused = {}
    def compact(node):
        signature = key(node)
        reusable = counts[signature] > 1 and len(signature) > 100
        placement = {"transform": node.get("transform")} if node.get("transform") else {}
        if reusable and signature in reused:
            return ET.Element(TAG + "use", {"href": "#" + reused[signature], **placement})
        result = ET.Element(node.tag, node.attrib)
        result.text = node.text
        for child in node:
            result.append(compact(child))
        if reusable:
            identifier = "s" + str(len(reused))
            reused[signature] = identifier
            result.set("id", identifier)
            result.attrib.pop("transform", None)
            definitions.append(result)
            return ET.Element(TAG + "use", {"href": "#" + identifier, **placement})
        return result
    width = max(size[0] for _, _, size in drawings)
    height = max(size[1] for _, _, size in drawings)
    max_columns = 16384 // width
    max_rows = 16384 // height
    if not max_columns or not max_rows or len(drawings) > max_columns * max_rows:
        raise ValueError("Vector sheet exceeds the source size limit")
    # Retain existing layouts when they fit; taller frames can require more
    # columns than the square-count heuristic chooses.
    columns = max(math.ceil(len(drawings) / max_rows),
                  min(math.ceil(math.sqrt(len(drawings))), max_columns))
    rows = math.ceil(len(drawings) / columns)
    if rows * height > 16384:
        raise ValueError("Vector sheet exceeds the source size limit")
    root = ET.Element(TAG + "svg", {"width": str(columns * width), "height": str(rows * height)})
    root.append(definitions)
    for index, (identifier, drawing, _) in enumerate(drawings):
        frame = compact(drawing)
        frame.set("id", identifier)
        frame.set("x", str(index % columns * width))
        frame.set("y", str(index // columns * height))
        root.append(frame)
    return ET.tostring(root, encoding="utf-8", xml_declaration=True)
