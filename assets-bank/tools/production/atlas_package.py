"""Create a deterministic portable atlas archive from existing delivery files."""
import io
import zipfile
from .files import atomic_write, contained


def create(root, output, manifest, pages):
    stream=io.BytesIO()
    with zipfile.ZipFile(stream,'w') as archive:
        for relative in sorted([manifest['delivery'],*pages]):
            source=contained(root,relative)
            name=source.relative_to(output).as_posix()
            entry=zipfile.ZipInfo(name,date_time=(1980,1,1,0,0,0))
            entry.compress_type=zipfile.ZIP_DEFLATED if name.endswith('.json') else zipfile.ZIP_STORED
            entry.external_attr=0o644<<16
            archive.writestr(entry,source.read_bytes())
    atomic_write(contained(root,manifest['package'],exists=False),stream.getvalue())
