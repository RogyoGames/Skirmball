"""Read self-contained sprite images and rasterize editable vector paint."""
from copy import copy, deepcopy
import io
import re
from xml.etree import ElementTree
from PIL import Image

SVG_RENDERER = "resvg_py/0.5.0/resvg/0.48.1"
SVG_NAMESPACE = "http://www.w3.org/2000/svg"
SVG_ELEMENTS = {"svg", "g", "defs", "title", "desc", "path", "rect", "circle", "ellipse",
                "polygon", "polyline", "line", "use", "linearGradient", "radialGradient", "stop", "clipPath"}


class SpriteImage:
    def __init__(self, path):
        self.path = path
        self.vector = None
        if path.suffix.lower() == ".svg":
            content = path.read_bytes()
            if b"<!DOCTYPE" in content.upper() or b"<!ENTITY" in content.upper():
                raise ValueError("SVG sources cannot declare document types or entities")
            try:
                self.vector = ElementTree.fromstring(content)
            except ElementTree.ParseError as error:
                raise ValueError("Invalid SVG source") from error
            self.validate_vector()
            self.elements = {}
            for element in self.vector.iter():
                identifier = element.get("id")
                if identifier:
                    if identifier in self.elements:
                        raise ValueError("Duplicate SVG element id")
                    self.elements[identifier] = element
            self.size = tuple(self.dimension(name) for name in ("width", "height"))
        elif path.suffix.lower() in (".png", ".webp"):
            with Image.open(path) as image:
                image.verify()
            with Image.open(path) as image:
                self.size = image.size
        else:
            raise ValueError("Sprite inputs are SVG, PNG or WebP")
        if max(self.size) > 16384:
            raise ValueError("Source dimensions exceed 16384")

    def dimension(self, name):
        value = self.vector.get(name, "")
        match = re.fullmatch(r"([1-9][0-9]*)(?:px)?", value.strip())
        if not match:
            raise ValueError("SVG width/height must be explicit positive integer pixels")
        return int(match[1])

    def validate_vector(self):
        if self.vector.tag != "{" + SVG_NAMESPACE + "}svg":
            raise ValueError("SVG source requires the SVG namespace")
        for element in self.vector.iter():
            if element.tag not in {"{" + SVG_NAMESPACE + "}" + name for name in SVG_ELEMENTS}:
                raise ValueError("SVG source uses an unsupported element: " + element.tag)
            for attribute, value in element.attrib.items():
                name = attribute.rsplit("}", 1)[-1]
                if name == "style" or name.lower().startswith("on"):
                    raise ValueError("SVG uses presentation attributes, without CSS or event handlers")
                if name == "href" and not value.startswith("#"):
                    raise ValueError("SVG references must be local fragments")
                if name == "base":
                    raise ValueError("SVG cannot redefine its resource base")
                for target in re.findall(r"url\(\s*([^)]*)\)", value, re.IGNORECASE):
                    if not target.strip("\"' ").startswith("#"):
                        raise ValueError("SVG paint references must be local fragments")

    def rgba(self, palette=None):
        palette = {old.lower(): new for old, new in (palette or {}).items()}
        if self.vector is not None:
            import resvg_py
            if "resvg_py/" + resvg_py.__version__ + "/resvg/" + resvg_py.__resvg_version__ != SVG_RENDERER:
                raise ValueError("Install the pinned SVG renderer from requirements.txt")
            vector = deepcopy(self.vector)
            for element in vector.iter():
                for name in ("fill", "stroke", "stop-color"):
                    value = element.get(name, "").lower()
                    if value in palette:
                        element.set(name, palette[value])
            pixels = resvg_py.svg_to_bytes(svg_string=ElementTree.tostring(vector, encoding="unicode"),
                                           skip_system_fonts=True)
            with Image.open(io.BytesIO(pixels)) as image:
                return image.convert("RGBA")
        with Image.open(self.path) as original:
            image = original.convert("RGBA")
        if palette:
            mapping = {tuple(bytes.fromhex(old[1:])): tuple(bytes.fromhex(new[1:])) for old, new in palette.items()}
            image.putdata([(*mapping.get(pixel[:3], pixel[:3]), pixel[3]) for pixel in image.getdata()])
        return image

    def select(self, identifier):
        """Select a named SVG viewport and only its reachable local definitions."""
        if self.vector is None:
            raise ValueError("Named frames require SVG source")
        frame = self.elements.get(identifier)
        if frame is None or frame.tag != "{" + SVG_NAMESPACE + "}svg":
            raise ValueError("Named frame must select an SVG viewport: " + identifier)
        selected = copy(self)
        selected.vector = deepcopy(frame)
        for name in ("id", "x", "y"):
            selected.vector.attrib.pop(name, None)
        for node in list(selected.vector.iter()):
            for child in list(node):
                if child.tag == "{" + SVG_NAMESPACE + "}defs":
                    node.remove(child)
        definitions = ElementTree.Element("{" + SVG_NAMESPACE + "}defs")
        visited = set()
        active = set()
        def visit(node):
            for child in node.iter():
                references = []
                for name, value in child.attrib.items():
                    if name.rsplit("}", 1)[-1] == "href":
                        references.append(value[1:])
                    references.extend(target.strip("\"' ")[1:] for target in re.findall(r"url\(\s*([^)]*)\)", value))
                for reference in references:
                    if reference in active:
                        raise ValueError("Cyclic SVG definition")
                    if reference in visited:
                        continue
                    definition = self.elements.get(reference)
                    if definition is None:
                        raise ValueError("Missing SVG definition: " + reference)
                    active.add(reference)
                    visit(definition)
                    active.remove(reference)
                    visited.add(reference)
                    definitions.append(deepcopy(definition))
        visit(selected.vector)
        # Compact sheets keep their reusable definitions at the sheet root.
        selected.vector.insert(0, definitions)
        selected.size = tuple(selected.dimension(name) for name in ("width", "height"))
        return selected
