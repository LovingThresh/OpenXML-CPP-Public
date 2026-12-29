"""
C++ Enum generator.

This module generates C++ enum class definitions for OpenXML schema enumerations.
Each enum is generated as a strongly-typed enum class with:
- String conversion methods (to/from XML value)
- Validity checking
- Version-aware validation
"""

from typing import List, Tuple, Optional, Dict
from pathlib import Path

from .output import write_if_changed
from .models import SchemaEnum, SchemaEnumFacet, SchemaNamespace, OfficeVersion
from .loaders import GeneratorContext
from .cpp_writer import CppWriter


class EnumGenerator:
    """
    Generator for C++ enum classes.

    Generates header files for OpenXML schema enumerations with proper
    string conversions and validation.
    """

    def __init__(self, context: GeneratorContext, output_dir: str):
        """
        Initialize the generator.

        Args:
            context: Generator context with loaded data
            output_dir: Output directory for generated files
        """
        self.context = context
        self.output_dir = Path(output_dir)
        self.include_dir = self.output_dir / "gen_include"
        self.src_dir = self.output_dir / "gen_src"

    def generate_namespace_enums(self, schema_ns: SchemaNamespace) -> Tuple[List[str], List[str]]:
        """
        Generate all enums for a namespace.

        Args:
            schema_ns: Schema namespace containing enums

        Returns:
            Tuple of (header_files, source_files) generated
        """
        if not schema_ns.enums:
            return [], []

        cpp_namespace = self.context.loader.get_cpp_namespace_for_uri(schema_ns.target_namespace)
        if not cpp_namespace:
            cpp_namespace = "openxml"

        # Generate combined enum header for the namespace
        header_path, source_path = self._generate_enum_file(schema_ns, cpp_namespace)

        return [header_path] if header_path else [], [source_path] if source_path else []

    def generate_enums_for_namespace(self, enums: List[SchemaEnum],
                                     cpp_namespace: str) -> Tuple[List[str], List[str]]:
        """
        Generate enums for a specific C++ namespace.

        This method is used when enums from multiple schema URIs need to be
        aggregated into a single Enums.hpp file for the target C++ namespace.

        Args:
            enums: List of all enums for this C++ namespace
            cpp_namespace: Target C++ namespace

        Returns:
            Tuple of (header_files, source_files) generated
        """
        if not enums:
            return [], []

        ns_path = cpp_namespace.replace("::", "/")
        header_path = self.include_dir / ns_path / "Enums.hpp"
        source_path = self.src_dir / ns_path / "Enums.cpp"

        header_path.parent.mkdir(parents=True, exist_ok=True)
        source_path.parent.mkdir(parents=True, exist_ok=True)

        # Generate header
        header_content = self._generate_enum_header(enums, cpp_namespace)
        schema_path = self.include_dir / "openxml/schema_enums" / Path(ns_path).relative_to("openxml") / "Enums.hpp"
        schema_path.parent.mkdir(parents=True, exist_ok=True)
        write_if_changed(schema_path, header_content)
        write_if_changed(header_path, '#pragma once\n#include "' + schema_path.relative_to(self.include_dir).as_posix() + '"\n')

        # Generate source
        source_content = self._generate_enum_source(enums, cpp_namespace)
        write_if_changed(source_path, source_content)

        return [str(header_path)], [str(source_path)]

    def _generate_enum_file(self, schema_ns: SchemaNamespace,
                           cpp_namespace: str) -> Tuple[Optional[str], Optional[str]]:
        """Generate combined enum file for namespace."""
        if not schema_ns.enums:
            return None, None

        ns_path = cpp_namespace.replace("::", "/")
        header_path = self.include_dir / ns_path / "Enums.hpp"
        source_path = self.src_dir / ns_path / "Enums.cpp"

        header_path.parent.mkdir(parents=True, exist_ok=True)
        source_path.parent.mkdir(parents=True, exist_ok=True)

        # Generate header
        header_content = self._generate_enum_header(schema_ns.enums, cpp_namespace)
        write_if_changed(header_path, header_content)

        # Generate source
        source_content = self._generate_enum_source(schema_ns.enums, cpp_namespace)
        write_if_changed(source_path, source_content)

        return str(header_path), str(source_path)

    def _generate_enum_header(self, enums: List[SchemaEnum], cpp_namespace: str) -> str:
        """Generate enum header file."""
        w = CppWriter()

        w.write_file_header()
        w.write_pragma_once()

        # Includes
        system_includes = ["string", "string_view", "optional"]
        w.write_includes(system_includes, system=True)
        w.newline()

        w.begin_namespace(cpp_namespace)

        for i, enum in enumerate(enums):
            if i > 0:
                w.newline()

            self._write_enum_definition(w, enum)

        w.newline()
        w.end_namespace(cpp_namespace)

        return w.get_output()

    def _generate_enum_source(self, enums: List[SchemaEnum], cpp_namespace: str) -> str:
        """Generate enum source file."""
        w = CppWriter()

        w.write_file_header()

        ns_path = cpp_namespace.replace("::", "/")
        w.write_include(f"{ns_path}/Enums.hpp")
        w.newline()

        w.write_includes(["stdexcept"], system=True)
        w.newline()

        w.begin_namespace(cpp_namespace)

        for i, enum in enumerate(enums):
            if i > 0:
                w.newline()

            self._write_enum_impl(w, enum)

        w.end_namespace(cpp_namespace)

        return w.get_output()

    def _write_enum_definition(self, w: CppWriter, enum: SchemaEnum) -> None:
        """Write enum class definition."""
        # Documentation
        summary = enum.summary or f"Defines the {enum.name} enumeration."
        if enum.version != OfficeVersion.Office2007:
            summary += f"\n\nAvailable in {enum.version.value} and later."
        w.write_doc_comment(summary)

        # Enum class declaration
        w.writeln(f"enum class {enum.name} {{")
        w.indent()

        # Enum values
        for i, facet in enumerate(enum.facets):
            # Documentation for each value
            if facet.comments:
                w.write_brief_comment(facet.comments)

            # Convert XML value to C++ identifier
            cpp_name = self._to_cpp_identifier(facet.name)

            # Handle duplicates (same name as enum)
            if cpp_name == enum.name:
                cpp_name += "Value"

            # Add version comment if newer
            version_comment = ""
            if facet.version != enum.version and facet.version != OfficeVersion.Office2007:
                version_comment = f"  // {facet.version.value}+"

            if i < len(enum.facets) - 1:
                w.writeln(f"{cpp_name},{version_comment}")
            else:
                w.writeln(f"{cpp_name}{version_comment}")

        w.dedent()
        w.writeln("};")
        w.newline()

        # Conversion functions declarations
        w.write_doc_comment(f"Converts {enum.name} to its XML string representation.",
                           params={"value": "Enum value to convert"},
                           returns="XML string value")
        w.writeln(f"[[nodiscard]] auto ToString({enum.name} value) -> std::string_view;")
        w.newline()

        w.write_doc_comment(f"Parses an XML string to {enum.name}.",
                           params={"str": "XML string to parse"},
                           returns="Parsed enum value, or nullopt if invalid")
        w.writeln(f"[[nodiscard]] auto Parse{enum.name}(std::string_view str) -> std::optional<{enum.name}>;")
        w.newline()

        w.write_doc_comment(f"Checks if a string is a valid {enum.name} value.",
                           params={"str": "String to check"},
                           returns="True if valid")
        w.writeln(f"[[nodiscard]] auto IsValid{enum.name}(std::string_view str) -> bool;")

    def _write_enum_impl(self, w: CppWriter, enum: SchemaEnum) -> None:
        """Write enum implementation."""
        # ToString implementation
        w.writeln(f"auto ToString({enum.name} value) -> std::string_view {{")
        w.indent()
        w.writeln("switch (value) {")
        w.indent()

        for facet in enum.facets:
            cpp_name = self._to_cpp_identifier(facet.name)
            if cpp_name == enum.name:
                cpp_name += "Value"

            w.writeln(f"case {enum.name}::{cpp_name}:")
            w.indent()
            w.writeln(f'return "{facet.value}";')
            w.dedent()

        w.writeln("default:")
        w.indent()
        w.writeln('return "";')
        w.dedent()

        w.dedent()
        w.writeln("}")
        w.dedent()
        w.writeln("}")
        w.newline()

        # Parse implementation
        w.writeln(f"auto Parse{enum.name}(std::string_view str) -> std::optional<{enum.name}> {{")
        w.indent()

        for facet in enum.facets:
            cpp_name = self._to_cpp_identifier(facet.name)
            if cpp_name == enum.name:
                cpp_name += "Value"

            w.writeln(f'if (str == "{facet.value}") {{')
            w.indent()
            w.writeln(f"return {enum.name}::{cpp_name};")
            w.dedent()
            w.writeln("}")

        w.writeln("return std::nullopt;")
        w.dedent()
        w.writeln("}")
        w.newline()

        # IsValid implementation
        w.writeln(f"auto IsValid{enum.name}(std::string_view str) -> bool {{")
        w.indent()
        w.writeln(f"return Parse{enum.name}(str).has_value();")
        w.dedent()
        w.writeln("}")

    def _to_cpp_identifier(self, name: str) -> str:
        """
        Convert an XML enum value name to a valid C++ identifier.

        Examples:
            "auto" -> "Auto" (reserved word)
            "default" -> "Default"
            "100ths" -> "Hundredths"
            "red" -> "Red"
        """
        if not name:
            return "Unknown"

        # Handle reserved words.
        # Includes C++11/14/17/20 keywords that could collide with enum value names.
        reserved = {
            "auto", "default", "class", "struct", "enum", "if", "else",
            "for", "while", "do", "switch", "case", "break", "continue",
            "return", "true", "false", "nullptr", "new", "delete",
            "public", "private", "protected", "virtual", "override",
            "const", "static", "inline", "explicit", "friend",
            "namespace", "using", "template", "typename", "typedef",
            "int", "char", "bool", "float", "double", "void", "long",
            "short", "unsigned", "signed", "volatile", "register",
            "extern", "mutable", "throw", "try", "catch", "operator",
            # C++20 keywords
            "concept", "requires", "co_await", "co_return", "co_yield", "export",
            # Traditional keyword missing from original list
            "asm",
        }

        # Convert first character to uppercase. This alone resolves most reserved-word
        # collisions (e.g. "default" -> "Default") because C++ keywords are lowercase.
        result = name[0].upper() + name[1:] if len(name) > 1 else name.upper()

        # Handle names starting with numbers
        if result[0].isdigit():
            # Map common numeric prefixes. Sorted longest-first so that "100" is
            # matched before "1", preventing "100ths" -> "One00ths" (BUG-1 fix).
            num_map = {
                "100": "Hundred",
                "0": "Zero", "1": "One", "2": "Two", "3": "Three",
                "4": "Four", "5": "Five", "6": "Six", "7": "Seven",
                "8": "Eight", "9": "Nine",
            }
            for prefix in sorted(num_map, key=len, reverse=True):
                if result.startswith(prefix):
                    result = num_map[prefix] + result[len(prefix):]
                    break
            else:
                result = "Value" + result

        # Replace invalid characters
        result = ''.join(c if c.isalnum() or c == '_' else '_' for c in result)

        return result
