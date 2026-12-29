"""Content-based caching for the schema generator."""
import hashlib
import os
from pathlib import Path
from tempfile import NamedTemporaryFile


def write_if_changed(path: Path, content: str) -> None:
    """Keep timestamps stable for the thousands of C++ build inputs."""
    data = content.replace("\n", os.linesep).encode("utf-8")
    if path.is_file() and path.read_bytes() == data:
        return
    tmp = NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(data)
        os.replace(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def tree_hash(directory: Path, patterns: tuple[str, ...]) -> str:
    digest = hashlib.sha256()
    for pattern in patterns:
        for path in sorted(directory.glob(pattern)):
            digest.update(path.relative_to(directory).as_posix().encode("utf-8"))
            digest.update(b"\0")
            digest.update(hashlib.sha256(path.read_bytes()).digest())
    return digest.hexdigest()


def generation_key(data_dir: Path, output_dir: Path) -> str:
    # Verify outputs too, so a missing/truncated file triggers repair.
    inputs = tree_hash(data_dir, ("**/*.json",))
    generator = tree_hash(Path(__file__).parent, ("**/*.py",))
    outputs = tree_hash(output_dir, ("CMakeLists.txt", "gen_src/**/*.cpp", "gen_src/*.cmake",
                                     "gen_include/**/*.hpp", "unity/*.cpp"))
    return f"{inputs} {generator} {outputs}"
