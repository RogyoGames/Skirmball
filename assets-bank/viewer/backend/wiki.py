"""Serve the maintained arena design and authoring guide as searchable articles."""
from pathlib import Path
import re

class WikiUnavailable(Exception):
    pass

def read_wiki():
    root = Path(__file__).resolve().parents[3] / "documentation"
    articles = []
    for document in (
        "development-manual", "contracts/game-rules", "contracts/cpp-architecture",
        "contracts/verification", "contracts/level-authoring", "releases/arena-178-handover",
        "studies/launch-and-online-play", "studies/online-technical-design",
    ):
        name = Path(document).name
        try:
            content = (root / f"{document}.md").read_text(encoding="utf-8")
        except OSError as error:
            raise WikiUnavailable from error
        parts = re.split(r"^## (.+)$", content, flags=re.MULTILINE)
        title, _, intro = parts[0].strip().partition("\n")
        articles.append({"id": name, "title": title.strip("# "), "group": title.strip("# "), "text": intro.strip()})
        for i in range(1, len(parts), 2):
            articles.append({"id": f"{name}-{i}", "title": parts[i], "group": title.strip("# "), "text": parts[i + 1].strip()})
    return {"articles": articles}
