"""
Main entry point for the OpenXML code generator.

Usage:
    python -m codegen [options]

Options:
    --data-dir PATH     Path to data directory (default: ./data)
    --output-dir PATH   Path to output directory (default: ./generated)
    --namespace URI     Generate only specific namespace
    --parts             Generate only parts
    --elements          Generate only elements
    --enums             Generate only enums
    --verbose           Enable verbose output
    --dry-run           Show what would be generated without writing files
"""

import argparse
import sys
import time
from pathlib import Path
from typing import List, Optional

from .output import generation_key, write_if_changed
from . import (
    GeneratorContext,
    ElementGenerator, PartGenerator, EnumGenerator,
    CMakeGenerator, ValidationGenerator,
)


def generate_unity_files(output_dir: Path) -> list[str]:
    """
    Generate per-module unity .cpp files under generated/unity/.

    Scans the gen_src/openxml/ directory after ALL generators have run so that
    element sources, enum sources, and any other per-namespace .cpp files are
    all included in the unity file.  The include paths are relative to the
    unity file so they work on any machine.

    Args:
        output_dir: Root generated/ directory.

    Returns:
        List of absolute paths to the generated unity files.
    """
    gen_src_openxml = output_dir / "gen_src" / "openxml"
    unity_dir = output_dir / "unity"
    unity_dir.mkdir(parents=True, exist_ok=True)

    generated_unity: list[str] = []
    for module_dir in sorted(gen_src_openxml.iterdir()):
        if not module_dir.is_dir():
            continue
        module = module_dir.name
        sources = sorted(p for p in module_dir.rglob("*.cpp") if p.name != "Enums.cpp")
        if not sources:
            continue

        unity_path = unity_dir / f"{module}_unity.cpp"
        lines = [
            "// Auto-generated Unity Build file",
            f"// Single translation unit for the '{module}' module.",
            "// Used in Release builds to reduce library size and compilation time.",
            "// DO NOT EDIT - changes will be overwritten on next code generation.",
            "",
        ]
        for src_path in sources:
            rel = Path("..") / "gen_src" / "openxml" / src_path.relative_to(gen_src_openxml)
            lines.append(f'#include "{rel.as_posix()}"')
        lines.append("")

        write_if_changed(unity_path, "\n".join(lines))
        generated_unity.append(str(unity_path))

    return generated_unity


def parse_args() -> argparse.Namespace:
    """Parse command line arguments."""
    parser = argparse.ArgumentParser(
        description="OpenXML C++ Code Generator",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__
    )

    parser.add_argument(
        "--data-dir",
        type=str,
        default="./data",
        help="Path to data directory containing JSON files"
    )

    parser.add_argument(
        "--output-dir",
        type=str,
        default="./generated",
        help="Path to output directory for generated code"
    )

    parser.add_argument(
        "--namespace",
        type=str,
        default=None,
        help="Generate only specific namespace URI"
    )

    parser.add_argument(
        "--parts",
        action="store_true",
        help="Generate only part classes"
    )

    parser.add_argument(
        "--elements",
        action="store_true",
        help="Generate only element classes"
    )

    parser.add_argument(
        "--enums",
        action="store_true",
        help="Generate only enum classes"
    )

    parser.add_argument(
        "--validation",
        action="store_true",
        help="Generate only validation metadata"
    )

    parser.add_argument(
        "--verbose", "-v",
        action="store_true",
        help="Enable verbose output"
    )

    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Show what would be generated without writing"
    )

    return parser.parse_args()


def main() -> int:
    """Main entry point."""
    args = parse_args()

    # Validate data directory
    data_dir = Path(args.data_dir)
    if not data_dir.exists():
        print(f"Error: Data directory not found: {data_dir}", file=sys.stderr)
        return 1

    # Create output directory
    output_dir = Path(args.output_dir)
    if not args.dry_run:
        output_dir.mkdir(parents=True, exist_ok=True)

    print(f"OpenXML Code Generator v2.0.0")
    print(f"Data directory: {data_dir.absolute()}")
    print(f"Output directory: {output_dir.absolute()}")
    print()

    generate_all = not (args.parts or args.elements or args.enums or args.validation)
    cacheable = generate_all and not args.namespace and not args.dry_run
    stamp = output_dir / ".codegen.sha256"
    if cacheable and stamp.is_file() and stamp.read_bytes() == generation_key(data_dir, output_dir).encode():
        print("Generated files are up to date.")
        return 0

    # Load data
    start_time = time.time()
    print("Loading data...")

    try:
        context = GeneratorContext(str(data_dir))
    except Exception as e:
        print(f"Error loading data: {e}", file=sys.stderr)
        return 1

    load_time = time.time() - start_time
    print(f"  Loaded in {load_time:.2f}s")

    # Print statistics
    namespaces = context.loader.get_all_schema_namespaces()
    parts = context.loader.get_all_parts()
    packages = context.loader.get_all_packages()

    total_types = sum(len(ns.types) for ns in namespaces.values())
    total_enums = sum(len(ns.enums) for ns in namespaces.values())

    print(f"  {len(namespaces)} namespaces")
    print(f"  {total_types} types")
    print(f"  {total_enums} enums")
    print(f"  {len(parts)} parts")
    print(f"  {len(packages)} packages")
    print()

    all_headers: List[str] = []
    all_sources: List[str] = []
    element_gen = None
    part_gen = None

    # Generate elements
    if generate_all or args.elements:
        print("Generating element classes...")
        element_gen = ElementGenerator(context, str(output_dir))

        for ns_uri, schema_ns in namespaces.items():
            if args.namespace and ns_uri != args.namespace:
                continue

            if args.verbose:
                print(f"  {ns_uri}: {len(schema_ns.types)} types")

            if not args.dry_run:
                headers, sources = element_gen.generate_namespace(schema_ns)
                all_headers.extend(headers)
                all_sources.extend(sources)

        print(f"  Generated {len(all_headers)} element files")
        print()

    # Generate enums
    if generate_all or args.enums:
        print("Generating enum classes...")
        enum_gen = EnumGenerator(context, str(output_dir))

        enum_headers = []
        enum_sources = []

        # Aggregate enums by C++ namespace (multiple schema URIs may map to same C++ namespace)
        cpp_ns_enums = {}  # Dict[str, List[SchemaEnum]]
        for ns_uri, schema_ns in namespaces.items():
            if args.namespace and ns_uri != args.namespace:
                continue

            if schema_ns.enums:
                cpp_ns = context.loader.get_cpp_namespace_for_uri(ns_uri)
                if cpp_ns not in cpp_ns_enums:
                    cpp_ns_enums[cpp_ns] = []
                cpp_ns_enums[cpp_ns].extend(schema_ns.enums)

                if args.verbose:
                    print(f"  {ns_uri}: {len(schema_ns.enums)} enums -> {cpp_ns}")

        # Generate one Enums.hpp per C++ namespace with all aggregated enums.
        # Multiple schema URIs may map to the same C++ namespace, so two enums
        # could share a Name; guard against that here (fail fast at generation
        # time) rather than emitting two `enum class X` definitions into one
        # header and producing a hard compile error with no diagnostic.
        if not args.dry_run:
            for cpp_ns, enums in cpp_ns_enums.items():
                seen: dict[str, str] = {}
                for enum in enums:
                    prior = seen.get(enum.name)
                    if prior is not None:
                        raise SystemExit(
                            f"Error: duplicate enum name '{enum.name}' in C++ namespace "
                            f"'{cpp_ns}' (from '{prior}' and a later schema). Each C++ "
                            f"namespace must have uniquely-named enums."
                        )
                    seen[enum.name] = getattr(enum, "namespace_uri", "?")
                headers, sources = enum_gen.generate_enums_for_namespace(enums, cpp_ns)
                enum_headers.extend(headers)
                enum_sources.extend(sources)

        all_headers.extend(enum_headers)
        all_sources.extend(enum_sources)
        print(f"  Generated {len(enum_headers)} enum files")
        print()

    # Generate parts (opt-in only; the single-boundary engine handles OPC parts directly)
    if args.parts:
        print("Generating part classes...")
        part_gen = PartGenerator(context, str(output_dir))

        if not args.dry_run:
            headers, sources = part_gen.generate_all_parts()
            all_headers.extend(headers)
            all_sources.extend(sources)

        print(f"  Generated {len(parts) + len(packages)} part files")
        print()

    # Generate validation metadata
    if generate_all or args.validation:
        print("Generating validation metadata...")
        validation_gen = ValidationGenerator(context, str(output_dir))

        if not args.dry_run:
            headers, sources = validation_gen.generate()
            all_headers.extend(headers)
            all_sources.extend(sources)

        print()

    # Generate CMake
    if not args.dry_run and all_headers:
        print("Generating CMakeLists.txt...")
        cmake_gen = CMakeGenerator(str(output_dir))
        cmake_path = cmake_gen.generate(all_headers, all_sources, element_gen, part_gen) if cacheable else output_dir / "CMakeLists.txt"
        print(f"  Generated {cmake_path}")
        print()

    # Generate unity build files.
    # Must run AFTER all other generators (elements, enums, parts) so that
    # every per-namespace .cpp file (including Enums.cpp) is already on disk.
    if not args.dry_run and (generate_all or args.elements):
        print("Generating unity build files...")
        unity_files = generate_unity_files(output_dir)
        print(f"  Generated {len(unity_files)} unity files")
        print()

    if cacheable:
        write_if_changed(stamp, generation_key(data_dir, output_dir))

    # Summary
    total_time = time.time() - start_time
    print(f"Generation complete in {total_time:.2f}s")
    print(f"  Total headers: {len(all_headers)}")
    print(f"  Total sources: {len(all_sources)}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
