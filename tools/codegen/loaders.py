"""
Data loaders for OpenXML schema, part, and namespace definitions.

This module provides comprehensive loading of all JSON data sources:
- data/namespaces.json - Namespace prefix mappings
- data/schemas/*.json - Full schema definitions
- data/typed/*.json - Strongly typed element mappings
- data/parts/*.json - Part definitions
- data/schematrons.json - Schematron validation rules
"""

import json
import os
from pathlib import Path
from typing import Dict, List, Optional, Any

from .models import (
    NamespaceInfo, SchemaNamespace, SchemaType, SchemaEnum,
    Part, StronglyTypedNamespace, StronglyTypedElement,
    QName, TypedQName, OfficeVersion
)


class DataLoader:
    """
    Central data loader for all OpenXML definitions.

    Loads and caches all data sources, providing unified access
    to namespaces, schemas, parts, and typed elements.
    """

    def __init__(self, data_dir: str):
        """
        Initialize the data loader.

        Args:
            data_dir: Path to the data directory containing JSON files
        """
        self.data_dir = Path(data_dir)
        self._namespaces: Dict[str, NamespaceInfo] = {}
        self._namespaces_by_uri: Dict[str, NamespaceInfo] = {}
        self._schemas: Dict[str, SchemaNamespace] = {}
        self._parts: Dict[str, Part] = {}
        self._packages: Dict[str, Part] = {}
        self._typed: Dict[str, StronglyTypedNamespace] = {}
        self._schematrons: Dict[str, List[Any]] = {}
        self._type_lookup: Dict[str, SchemaType] = {}
        self._loaded = False

    def load_all(self) -> None:
        """Load all data sources."""
        if self._loaded:
            return

        self._load_namespaces()
        self._load_schemas()
        self._load_parts()
        self._load_typed()
        self._load_schematrons()
        self._build_type_lookup()
        self._loaded = True

    def _load_namespaces(self) -> None:
        """Load namespace definitions from namespaces.json."""
        namespaces_file = self.data_dir / "namespaces.json"
        if not namespaces_file.exists():
            raise FileNotFoundError(f"Namespaces file not found: {namespaces_file}")

        with open(namespaces_file, 'r', encoding='utf-8') as f:
            data = json.load(f)

        for ns_data in data:
            ns_info = NamespaceInfo.from_dict(ns_data)
            self._namespaces[ns_info.prefix] = ns_info
            if ns_info.uri:
                self._namespaces_by_uri[ns_info.uri] = ns_info

    def _load_schemas(self) -> None:
        """Load all schema definitions from schemas/*.json."""
        schemas_dir = self.data_dir / "schemas"
        if not schemas_dir.exists():
            return

        for schema_file in sorted(schemas_dir.glob("*.json")):
            try:
                with open(schema_file, 'r', encoding='utf-8') as f:
                    data = json.load(f)

                if not data:  # Empty file
                    continue

                schema_ns = SchemaNamespace.from_dict(data)
                if schema_ns.target_namespace:
                    self._schemas[schema_ns.target_namespace] = schema_ns
            except json.JSONDecodeError:
                print(f"Warning: Failed to parse schema file: {schema_file}")
            except Exception as e:
                print(f"Warning: Error loading schema {schema_file}: {e}")

    def _load_parts(self) -> None:
        """Load all part definitions from parts/*.json."""
        parts_dir = self.data_dir / "parts"
        if not parts_dir.exists():
            return

        for part_file in sorted(parts_dir.glob("*.json")):
            try:
                with open(part_file, 'r', encoding='utf-8') as f:
                    data = json.load(f)

                part = Part.from_dict(data)
                if part.is_package:
                    self._packages[part.name] = part
                else:
                    self._parts[part.name] = part
            except json.JSONDecodeError:
                print(f"Warning: Failed to parse part file: {part_file}")
            except Exception as e:
                print(f"Warning: Error loading part {part_file}: {e}")

    def _load_typed(self) -> None:
        """Load strongly typed element mappings from typed/*.json."""
        typed_dir = self.data_dir / "typed"
        if not typed_dir.exists():
            return

        for typed_file in sorted(typed_dir.glob("*.json")):
            try:
                # Skip the nested namespaces.json if it exists
                if typed_file.name == "namespaces.json":
                    continue

                with open(typed_file, 'r', encoding='utf-8') as f:
                    data = json.load(f)

                if not data or not isinstance(data, list):
                    # Empty typed file (e.g. []). Log so the gap between schemas/
                    # and typed/ is visible: a typed companion exists but carries
                    # no element mappings for this namespace.
                    if isinstance(data, list) and len(data) == 0:
                        print(f"Warning: typed file is empty (no mappings): {typed_file.name}")
                    continue

                # Derive namespace URI from filename
                ns_uri = self._filename_to_namespace_uri(typed_file.stem)

                typed_ns = StronglyTypedNamespace.from_list(ns_uri, data)
                if typed_ns.namespace_uri:
                    self._typed[typed_ns.namespace_uri] = typed_ns
            except json.JSONDecodeError:
                print(f"Warning: Failed to parse typed file: {typed_file}")
            except Exception as e:
                print(f"Warning: Error loading typed {typed_file}: {e}")

    def _load_schematrons(self) -> None:
        """Load schematron validation rules from schematrons.json."""
        schematrons_file = self.data_dir / "schematrons.json"
        if not schematrons_file.exists():
            return

        try:
            with open(schematrons_file, 'r', encoding='utf-8') as f:
                data = json.load(f)

            # Schematrons is a list of rules with Context field
            if isinstance(data, list):
                for rule in data:
                    context = rule.get("Context", "")
                    if context:
                        if context not in self._schematrons:
                            self._schematrons[context] = []
                        self._schematrons[context].append(rule)
            elif isinstance(data, dict):
                # Schematrons are indexed by element QName
                for key, rules in data.items():
                    self._schematrons[key] = rules
        except json.JSONDecodeError:
            print(f"Warning: Failed to parse schematrons file")
        except Exception as e:
            print(f"Warning: Error loading schematrons: {e}")

    def _build_type_lookup(self) -> None:
        """Build lookup table for quick type access by name."""
        for schema_ns in self._schemas.values():
            for schema_type in schema_ns.types:
                key = str(schema_type.name)
                self._type_lookup[key] = schema_type

                # Also index by class name for convenience
                if schema_type.class_name:
                    prefix = schema_type.name.type.prefix
                    class_key = f"{prefix}:{schema_type.class_name}"
                    # Extensions may reuse a base type in a different element namespace.
                    existing = self._type_lookup.get(class_key)
                    if existing is None or existing.name.qname.prefix != prefix or schema_type.name.qname.prefix == prefix:
                        self._type_lookup[class_key] = schema_type

    def _filename_to_namespace_uri(self, filename: str) -> str:
        """Convert a filename like 'schemas_openxmlformats_org_...' to URI.

        E9: tightened to eliminate fuzzy guessing, which silently mis-attributed
        the five ``urn:schemas-microsoft-com:*`` typed files (office:excel /
        office:office / office:powerpoint / office:word / vml). Their dash-style
        stems convert to ``urn:schemas-microsoft-com/office/excel`` (slash),
        but the real URIs use a colon separator; the old fuzzy fallback then
        matched them to unrelated namespaces (e.g. vml -> office:office, the
        four office:* -> drawing/2010/main), making their typed-element data
        unreachable via the correct URI. The URN-colon fix below makes them
        direct-match; direct misses now warn instead of guessing.
        """
        # Common patterns in filenames
        uri = filename.replace('_', '/')
        uri = uri.replace('schemas/openxmlformats/org', 'http://schemas.openxmlformats.org')
        uri = uri.replace('schemas/microsoft/com', 'http://schemas.microsoft.com')
        uri = uri.replace('www/w3/org', 'http://www.w3.org')
        uri = uri.replace('schemas-microsoft-com', 'urn:schemas-microsoft-com')

        # urn:schemas-microsoft-com:* namespaces use ':' (not '/') between the
        # prefix and each segment (e.g. schemas-microsoft-com_vml ->
        # urn:schemas-microsoft-com:vml).
        if uri.startswith('urn:schemas-microsoft-com/'):
            uri = 'urn:schemas-microsoft-com:' + uri[len('urn:schemas-microsoft-com/'):].replace('/', ':')

        # Direct lookup only -- no fuzzy fallback. A miss surfaces as a warning
        # rather than a silent mis-attribution.
        if uri in self._namespaces_by_uri:
            return uri

        print(f"Warning: typed filename '{filename}' did not resolve to a known "
              f"namespace URI (converted='{uri}'); leaving as-is")
        return uri

    # =========================================================================
    # Public API
    # =========================================================================

    def get_namespace_info(self, prefix: str) -> Optional[NamespaceInfo]:
        """Get namespace info by prefix."""
        return self._namespaces.get(prefix)

    def get_namespace_info_by_uri(self, uri: str) -> Optional[NamespaceInfo]:
        """Get namespace info by URI."""
        return self._namespaces_by_uri.get(uri)

    def get_all_namespaces(self) -> Dict[str, NamespaceInfo]:
        """Get all namespace definitions."""
        return self._namespaces.copy()

    def get_schema_namespace(self, uri: str) -> Optional[SchemaNamespace]:
        """Get schema namespace by URI."""
        return self._schemas.get(uri)

    def get_all_schema_namespaces(self) -> Dict[str, SchemaNamespace]:
        """Get all schema namespaces."""
        return self._schemas.copy()

    def get_part(self, name: str) -> Optional[Part]:
        """Get part definition by name."""
        return self._parts.get(name) or self._packages.get(name)

    def get_all_parts(self) -> Dict[str, Part]:
        """Get all part definitions (excluding packages)."""
        return self._parts.copy()

    def get_all_packages(self) -> Dict[str, Part]:
        """Get all package definitions."""
        return self._packages.copy()

    def get_typed_namespace(self, uri: str) -> Optional[StronglyTypedNamespace]:
        """Get strongly typed namespace by URI."""
        return self._typed.get(uri)

    def get_type(self, name: TypedQName) -> Optional[SchemaType]:
        """Get schema type by typed QName."""
        return self._type_lookup.get(str(name))

    def get_type_by_class(self, prefix: str, class_name: str) -> Optional[SchemaType]:
        """Get schema type by class name."""
        return self._type_lookup.get(f"{prefix}:{class_name}")

    def get_schematrons(self, qname: QName) -> List[Any]:
        """Get schematron rules for an element."""
        return self._schematrons.get(str(qname), [])

    def find_type_class_name(self, name: TypedQName) -> Optional[str]:
        """Find the class name for a typed QName."""
        # First check the type lookup
        schema_type = self.get_type(name)
        if schema_type and schema_type.class_name:
            return schema_type.class_name

        # Then check typed mappings
        ns_info = self.get_namespace_info(name.type.prefix)
        if ns_info:
            typed_ns = self.get_typed_namespace(ns_info.uri)
            if typed_ns:
                for elem in typed_ns.elements:
                    if elem.name == name:
                        return elem.class_name

        return None

    def get_typed_element_by_qname(self, prefix: str, local_name: str) -> Optional[StronglyTypedElement]:
        """
        Find a strongly typed element by its element QName.

        This looks up the element by its element name (prefix:local_name),
        not by its type name. Useful for resolving root element class names in Part generation.

        Args:
            prefix: The namespace prefix (e.g., "ds", "w")
            local_name: The element local name (e.g., "datastoreItem", "document")

        Returns:
            The StronglyTypedElement if found, None otherwise
        """
        # Get namespace info to find the URI
        ns_info = self.get_namespace_info(prefix)
        if not ns_info:
            return None

        # Get the typed namespace
        typed_ns = self.get_typed_namespace(ns_info.uri)
        if not typed_ns:
            return None

        # Search for element with matching qname
        for elem in typed_ns.elements:
            if elem.name.qname.prefix == prefix and elem.name.qname.name == local_name:
                return elem

        return None

    def get_cpp_namespace(self, prefix: str) -> str:
        """Get C++ namespace for a prefix."""
        ns_info = self.get_namespace_info(prefix)
        if ns_info:
            return ns_info.cpp_namespace
        return "openxml"

    def get_cpp_namespace_for_uri(self, uri: str) -> str:
        """Get C++ namespace for a URI."""
        ns_info = self.get_namespace_info_by_uri(uri)
        if ns_info:
            return ns_info.cpp_namespace
        return "openxml"


class GeneratorContext:
    """
    Context for code generation containing all loaded data and utilities.

    Provides a unified interface for generators to access data and
    perform common operations like name resolution and type mapping.
    """

    def __init__(self, data_dir: str):
        """
        Initialize the generator context.

        Args:
            data_dir: Path to the data directory
        """
        self.loader = DataLoader(data_dir)
        self.loader.load_all()

        # Type mapping from schema types to C++ types
        self._type_map = self._build_type_map()

    def _build_type_map(self) -> Dict[str, str]:
        """Build mapping from schema value types to C++ types."""
        return {
            "StringValue": "std::optional<std::string>",
            "Int32Value": "std::optional<int32_t>",
            "UInt32Value": "std::optional<uint32_t>",
            "Int64Value": "std::optional<int64_t>",
            "UInt64Value": "std::optional<uint64_t>",
            "BooleanValue": "std::optional<bool>",
            "DoubleValue": "std::optional<double>",
            "SingleValue": "std::optional<float>",
            "DecimalValue": "std::optional<double>",
            "DateTimeValue": "std::optional<std::string>",
            "ByteValue": "std::optional<uint8_t>",
            "SByteValue": "std::optional<int8_t>",
            "IntegerValue": "std::optional<int64_t>",
            "HexBinaryValue": "std::optional<std::string>",
            "Base64BinaryValue": "std::optional<std::string>",
            "OnOffValue": "std::optional<bool>",
            "TrueFalseValue": "std::optional<bool>",
            "TrueFalseBlankValue": "std::optional<std::optional<bool>>",
        }

    def get_cpp_type(self, schema_type: str) -> str:
        """
        Convert a schema type to C++ type.

        Args:
            schema_type: Schema type string (e.g., "StringValue", "EnumValue<...>")

        Returns:
            C++ type string
        """
        # Check direct mapping
        if schema_type in self._type_map:
            return self._type_map[schema_type]

        # Handle EnumValue<T>
        if schema_type.startswith("EnumValue<"):
            # Extract the enum type
            enum_type = schema_type[10:-1]  # Remove "EnumValue<" and ">"
            # Convert to C++ enum type
            cpp_enum = self._convert_enum_type(enum_type)
            return f"std::optional<{cpp_enum}>"

        # Handle ListValue<T>
        if schema_type.startswith("ListValue<"):
            inner = schema_type[10:-1]
            cpp_inner = self.get_cpp_type(inner)
            return f"std::vector<{cpp_inner}>"

        # Default to string
        return "std::optional<std::string>"

    # Special namespace mappings where .NET names don't match C++ names
    _NAMESPACE_MAP = {
        "EMMA": "eMMA",
        "InkML": "inkML",
        "VML": "vml",
    }

    def _convert_enum_type(self, enum_type: str) -> str:
        """Convert a schema enum type to C++ enum type with fully qualified namespace."""
        # Format like "DocumentFormat.OpenXml.Wordprocessing.VerticalMergeRevisionValues"
        # or "DocumentFormat.OpenXml.Office2010.Drawing.BlackWhiteModeValues"
        parts = enum_type.split('.')

        # Skip "DocumentFormat.OpenXml" prefix
        if len(parts) >= 3 and parts[0] == "DocumentFormat" and parts[1] == "OpenXml":
            parts = parts[2:]  # Remove prefix

        if not parts:
            return enum_type

        # Last part is the enum name
        enum_name = parts[-1]
        # Remaining parts form the namespace
        ns_parts = parts[:-1]

        if not ns_parts:
            return f"openxml::{enum_name}"

        # Convert namespace parts to C++ style
        cpp_ns_parts = []
        for part in ns_parts:
            # Check special mappings first
            if part in self._NAMESPACE_MAP:
                cpp_ns_parts.append(self._NAMESPACE_MAP[part])
            elif part and part[0].isupper():
                # Convert PascalCase to camelCase
                cpp_ns_parts.append(part[0].lower() + part[1:])
            else:
                cpp_ns_parts.append(part)

        cpp_namespace = "openxml::" + "::".join(cpp_ns_parts)
        return f"{cpp_namespace}::{enum_name}"

    def find_class_name(self, name: TypedQName, fully_qualified: bool = True) -> str:
        """
        Find the C++ class name for a typed QName.

        Args:
            name: TypedQName to look up
            fully_qualified: Whether to include namespace

        Returns:
            C++ class name (possibly with namespace)
        """
        class_name = self.loader.find_type_class_name(name)
        if not class_name:
            # Fallback: derive from QName
            class_name = self._derive_class_name(name.qname.name)

        if fully_qualified:
            # Use qname.prefix for the element's actual namespace
            cpp_ns = self.loader.get_cpp_namespace(name.qname.prefix)
            return f"{cpp_ns}::{class_name}"

        return class_name

    def _derive_class_name(self, local_name: str) -> str:
        """Derive a class name from a local element name."""
        if not local_name:
            return "Unknown"
        # Convert camelCase or lowercase to PascalCase
        return local_name[0].upper() + local_name[1:]

    def get_base_class(self, schema_type: SchemaType) -> str:
        """
        Determine the appropriate base class for a schema type.

        Args:
            schema_type: The schema type definition

        Returns:
            Base class name
        """
        if schema_type.is_part:
            return "OpenXmlCompositeElement"

        if schema_type.is_derived and schema_type.base_class:
            # For derived types, use the specified base class
            return schema_type.base_class

        # Some schema types carry a BaseClass that is a hand-written C++ class
        # (not code-generated) but are NOT marked with IsDerived=true.
        # Recognise these by exclusion: if base_class is set and is NOT one of
        # the standard OpenXml core classes, honour it regardless of IsDerived.
        _CORE_CLASSES = {
            "OpenXmlCompositeElement", "OpenXmlLeafElement",
            "OpenXmlLeafTextElement", "OpenXmlElement",
            "OpenXmlPartRootElement",
        }
        if schema_type.base_class and schema_type.base_class not in _CORE_CLASSES:
            return schema_type.base_class

        if schema_type.is_leaf_text:
            return "OpenXmlLeafTextElement"

        if schema_type.is_leaf_element:
            return "OpenXmlLeafElement"

        # Default to composite element
        return "OpenXmlCompositeElement"

    def get_include_path(self, schema_type: SchemaType) -> str:
        """
        Get the include file path for a schema type.

        Args:
            schema_type: The schema type definition

        Returns:
            Include path relative to gen_include
        """
        cpp_ns = self.loader.get_cpp_namespace(schema_type.name.type.prefix)
        # Convert namespace to path: "openxml::wordprocessing" -> "openxml/wordprocessing"
        ns_path = cpp_ns.replace("::", "/")
        return f"{ns_path}/{schema_type.class_name}.hpp"
