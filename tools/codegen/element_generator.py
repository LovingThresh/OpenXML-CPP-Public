"""
C++ Element class generator.

This module generates C++ header and source files for OpenXML element types.
It produces properly structured code with:
- Correct inheritance hierarchy
- Text methods for leaf elements
- Attribute accessors
- Child element accessors
- Clone and serialization methods
"""

from typing import List, Set, Tuple, Optional
from pathlib import Path

from .schema_domains import domain
from .child_accessors import ChildAccessorWriter
from .element_extensions import ELEMENT_INCLUDES, ELEMENT_METHODS
from .output import write_if_changed
from .models import OfficeVersion, SchemaNamespace, SchemaType
from .loaders import GeneratorContext
from .cpp_writer import CppWriter
from .identifiers import sanitize_property_name

# Kill switch for order-aware child setters (Phase 4). Flip to False and
# regenerate to revert every setter to the legacy RemoveChild+AppendChild
# behavior (equivalent rollback, no source changes required).
ORDER_AWARE_SETTERS = True

# MinGW consumers need these move constructors in the DLL because the
# inline defaulted constructors otherwise reference unexported vtables.
MINGW_DLL_MOVE_CONSTRUCTORS = {
    ("openxml::spreadsheet", "Row"),
    ("openxml::spreadsheet", "Workbook"),
    ("openxml::wordprocessing", "Document"),
    ("openxml::wordprocessing", "Paragraph"),
}
MINGW_DLL_MOVE_GUARD = "#if defined(__MINGW32__) && defined(OPENXML_BUILD_SHARED) && defined(OPENXML_EXPORT_GENERATED)"

class ElementGenerator(ChildAccessorWriter):
    """
    Generator for C++ element classes.

    Generates header (.hpp) and source (.cpp) files for each schema type,
    with proper inheritance, attributes, and child element handling.
    """

    def __init__(self, context: GeneratorContext, output_dir: str):
        """
        Initialize the generator.

        Args:
            context: Generator context with loaded data
            output_dir: Output directory for generated files
        """
        self.context = context
        self.order_aware_setters = ORDER_AWARE_SETTERS
        self.output_dir = Path(output_dir)
        self.include_dir = self.output_dir / "gen_include"
        self.src_dir = self.output_dir / "gen_src"
        self.registrations = []
        self.accessors = []

    def generate_namespace(self, schema_ns: SchemaNamespace) -> Tuple[List[str], List[str]]:
        """
        Generate all elements for a namespace.

        Args:
            schema_ns: Schema namespace to generate

        Returns:
            Tuple of (header_files, source_files) generated
        """
        header_files = []
        source_files = []

        for schema_type in schema_ns.types:
            if not schema_type.class_name:
                continue

            # Skip special internal types
            if "openxmlsdk" in schema_type.name.qname.name.lower():
                continue

            header, source = self.generate_type(schema_type, schema_ns.target_namespace)
            if header:
                header_files.append(header)
            if source:
                source_files.append(source)

        return header_files, source_files

    def generate_type(self, schema_type: SchemaType, namespace_uri: str) -> Tuple[Optional[str], Optional[str]]:
        """
        Generate header and source files for a single type.

        Args:
            schema_type: Schema type to generate
            namespace_uri: Namespace URI

        Returns:
            Tuple of (header_path, source_path) or (None, None) if skipped
        """
        cpp_namespace = self.context.loader.get_cpp_namespace_for_uri(namespace_uri)
        if not cpp_namespace:
            cpp_namespace = "openxml"

        # Determine output paths
        ns_path = cpp_namespace.replace("::", "/")
        header_path = self.include_dir / ns_path / f"{schema_type.class_name}.hpp"
        source_path = self.src_dir / ns_path / f"{schema_type.class_name}.cpp"

        # Ensure directories exist
        header_path.parent.mkdir(parents=True, exist_ok=True)
        source_path.parent.mkdir(parents=True, exist_ok=True)

        # Generate header
        header_content = self._generate_header(schema_type, cpp_namespace)
        write_if_changed(header_path, header_content)

        # Generate source
        source_content = self._generate_source(schema_type, cpp_namespace)
        write_if_changed(source_path, source_content)

        includes = self._collect_impl_includes(schema_type, cpp_namespace)
        owner = self._accessor_owner(schema_type, cpp_namespace, includes)
        if owner:
            self.accessors.append(self._emit_accessors(schema_type, cpp_namespace, includes, owner))
        if not schema_type.is_abstract:
            info = self.context.loader.get_namespace_info(schema_type.name.qname.prefix)
            self.registrations.append((domain(cpp_namespace), cpp_namespace, schema_type.class_name,
                                       schema_type.name.qname.name, info.uri if info else ""))
        return str(header_path), str(source_path)

    def _generate_header(self, schema_type: SchemaType, cpp_namespace: str) -> str:
        """Generate header file content."""
        w = CppWriter()

        # File header and pragma
        w.write_file_header()
        w.write_pragma_once()

        # Collect includes
        includes = self._collect_includes(schema_type, cpp_namespace)
        system_includes = ["memory", "optional", "string", "string_view", "vector", "span"]

        # Write includes
        w.write_includes(system_includes, system=True)
        w.newline()
        w.write_includes(includes, system=False)
        w.newline()

        # Forward declarations for OTHER namespaces (before entering our namespace)
        self._write_other_ns_forward_declarations(w, schema_type, cpp_namespace)

        # Namespace
        w.begin_namespace(cpp_namespace)

        # Forward declarations for SAME namespace
        self._write_same_ns_forward_declarations(w, schema_type, cpp_namespace)

        # Class documentation
        self._write_class_doc(w, schema_type)

        # Class definition
        base_class = self._get_base_class_name(schema_type, cpp_namespace)
        w.begin_class(schema_type.class_name, base_class,
                      final=not schema_type.is_abstract)
        w.write_access_specifier("public")
        w.indent()

        # Type identity
        self._write_type_identity(w, schema_type)
        w.writeln(f'static constexpr std::string_view kCppType = "{cpp_namespace}::{schema_type.class_name}";')
        w.newline()

        # Constructors and destructor
        self._write_constructors(w, schema_type, cpp_namespace)
        w.newline()

        # Non-abstract classes need Clone and element identity methods
        if not schema_type.is_abstract:
            # Clone method
            self._write_clone_method(w, schema_type)
            w.newline()

            # Element identity methods
            self._write_element_identity(w, schema_type)
            w.newline()

        # Text methods for leaf text elements
        # NOTE: Don't generate text methods - they're inherited from OpenXmlLeafTextElement
        # The base class provides GetText(), SetText(), AppendText(), ClearText(), IsEmpty(), GetInnerXml()

        # Attribute accessors
        if schema_type.attributes:
            self._write_attribute_accessors(w, schema_type)
            w.newline()

        # Child element accessors (for composite elements)
        if not schema_type.is_leaf and schema_type.children:
            self._write_child_accessors(w, schema_type, cpp_namespace)
            w.newline()

        # Matrix inline domain helpers on targeted element classes
        matrix_methods = ELEMENT_METHODS.get((cpp_namespace, schema_type.class_name))
        if matrix_methods:
            for m in matrix_methods:
                w.writeln(m)
            w.newline()

        # Protected section (always emitted: every class now declares
        # CopyAttributesTo for the Phase 5 Clone inheritance chain).
        w.dedent()
        w.write_access_specifier("protected")
        w.indent()
        self._write_protected_members(w, schema_type)

        # Private section
        w.dedent()
        w.write_access_specifier("private")
        w.indent()
        self._write_private_members(w, schema_type)

        w.dedent()
        w.end_class()
        w.newline()

        w.end_namespace(cpp_namespace)

        return w.get_output()

    def _generate_source(self, schema_type: SchemaType, cpp_namespace: str) -> str:
        """Generate source file content."""
        w = CppWriter()

        # File header
        w.write_file_header()

        # Include own header
        ns_path = cpp_namespace.replace("::", "/")
        w.write_include(f"{ns_path}/{schema_type.class_name}.hpp")
        w.newline()

        # Additional includes for implementation
        impl_includes = self._collect_impl_includes(schema_type, cpp_namespace)
        separate = self._accessor_owner(schema_type, cpp_namespace, impl_includes)
        if not separate and not schema_type.is_leaf and any(self._child_properties(schema_type)):
            w.write_includes(impl_includes, system=False)
            w.newline()
        if not schema_type.is_abstract or schema_type.attributes:
            w.write_include("pugixml.hpp", system=True)
            w.newline()

        # ListValue (std::vector<std::optional<X>>) attributes need whitespace
        # tokenization helpers for symmetric read/write of list attributes.
        if any(self.context.get_cpp_type(a.type).startswith("std::vector<")
               for a in schema_type.attributes):
            w.write_include("sstream", system=True)        # std::istringstream
            w.write_include("charconv", system=True)       # std::from_chars (no-throw numeric parse)
            w.write_include("system_error", system=True)   # std::errc
            if any(self.context.get_cpp_type(a.type) in ("std::vector<std::optional<double>>",
                                                         "std::vector<std::optional<float>>")
                   for a in schema_type.attributes):
                w.write_include("openxml/compat/Charconv.hpp", system=True)
            w.newline()

        # SerializeAttributesTo (typed-member direct serialization hot path)
        # calls openxml::internal::EscapeXmlTo for every emitted attribute.
        if schema_type.attributes:
            w.write_include("openxml/internal/XmlEscape.hpp")
            w.newline()

        # Namespace
        w.begin_namespace(cpp_namespace)

        # Static members
        self._write_static_definitions(w, schema_type)
        w.newline()

        # Constructor implementations
        self._write_constructor_impls(w, schema_type, cpp_namespace)
        w.newline()

        # CopyAttributesTo is needed by every class that participates in a
        # Clone inheritance chain, including abstract bases (derived classes
        # call Base::CopyAttributesTo). Generate it unconditionally.
        self._write_copy_attributes_impl(w, schema_type)
        w.newline()

        # Non-abstract classes need Clone, GetLocalName, GetNamespaceUri, LoadFromXmlNode
        if not schema_type.is_abstract:
            # Clone implementation
            self._write_clone_impl(w, schema_type)
            w.newline()

            # Element identity implementations
            self._write_element_identity_impls(w, schema_type)
            w.newline()

            # LoadFromXmlNode implementation
            self._write_load_from_xml_impl(w, schema_type)
            w.newline()
        elif schema_type.attributes:
            # Abstract class with attributes: generate LoadFromXmlNode to load inherited attributes
            # This allows derived classes to call base class LoadFromXmlNode
            self._write_load_from_xml_impl(w, schema_type)
            w.newline()

        # Text method implementations
        # NOTE: Don't generate - inherited from OpenXmlLeafTextElement

        # Attribute implementations
        if schema_type.attributes:
            self._write_attribute_impls(w, schema_type)
            w.newline()

            # Attribute serialization implementations (for all classes with attributes)
            self._write_attribute_serialization_impls(w, schema_type)
            w.newline()

            # Direct typed-member serialization hot path (bypasses
            # GetAttributeNames/GetAttribute on the Save/GetOuterXml hot loop).
            self._write_attribute_serialize_impl(w, schema_type)
            w.newline()

        if not separate and not schema_type.is_leaf and schema_type.children:
            self._write_child_accessor_impls(w, schema_type, cpp_namespace)
        if not schema_type.is_abstract:
            cls = schema_type.class_name
            w.writeln(f"auto MakeSchema{cls}() -> std::unique_ptr<openxml::core::OpenXmlElement> {{")
            w.writeln(f"    return std::make_unique<{cls}>();")
            w.writeln("}")
        w.end_namespace(cpp_namespace)

        return w.get_output()

    # =========================================================================
    # Include Collection
    # =========================================================================

    def _collect_includes(self, schema_type: SchemaType, cpp_namespace: str) -> List[str]:
        """Collect required include files."""
        includes = set()

        # Export macros (OPENXML_GENERATED_API on generated classes)
        includes.add("openxml/export.hpp")

        # Metadata include (for GetMetadata)
        includes.add("openxml/metadata/Metadata.hpp")

        # Base class include
        base = self.context.get_base_class(schema_type)
        if base == "OpenXmlCompositeElement":
            includes.add("openxml/core/OpenXmlCompositeElement.hpp")
        elif base == "OpenXmlLeafElement":
            includes.add("openxml/core/OpenXmlLeafElement.hpp")
        elif base == "OpenXmlLeafTextElement":
            includes.add("openxml/core/OpenXmlLeafElement.hpp")
        elif base not in {"OpenXmlElement", "OpenXmlPartRootElement"}:
            # Generated derived base classes AND hand-written base classes
            # (e.g. CustomXmlElement) both live under the same namespace path.
            includes.add(f"{cpp_namespace.replace('::', '/')}/{base}.hpp")

        # Enum declarations live in the independent schema-enum layer.
        enum_namespaces = self._collect_enum_namespaces(schema_type)
        if enum_namespaces:
            # EnumValue types require OpenXmlLeafElement.hpp
            includes.add("openxml/core/OpenXmlLeafElement.hpp")
            # Only include Enums.hpp for namespaces that actually have enums
            for enum_ns in enum_namespaces:
                enum_path = enum_ns.replace("::", "/")
                includes.add("openxml/schema_enums/Enums.hpp" if enum_path == "openxml" else f"openxml/schema_enums/{enum_path[8:]}/Enums.hpp")

        # NOTE: Do NOT include headers for child elements in different namespaces here
        # as it can cause circular dependencies. Use forward declarations instead.
        # Child element headers are included in the source file.
        for extra_inc in ELEMENT_INCLUDES.get((cpp_namespace, schema_type.class_name), []):
            includes.add(extra_inc)

        return sorted(includes)

    def _collect_enum_namespaces(self, schema_type: SchemaType) -> Set[str]:
        """Collect namespaces that have enum types used in attributes."""
        namespaces = set()

        for attr in schema_type.attributes:
            # Handle both "EnumValue<...>" and "ListValue<EnumValue<...>>"
            attr_type = attr.type
            if "EnumValue<" in attr_type:
                # Extract the enum type from EnumValue<...>
                start = attr_type.find("EnumValue<") + 10
                end = attr_type.find(">", start)
                if end > start:
                    enum_type = attr_type[start:end]
                    cpp_ns = self._map_enum_to_cpp_namespace(enum_type)
                    if cpp_ns:
                        namespaces.add(cpp_ns)

        return namespaces

    # Special namespace mappings where .NET names don't match C++ names
    _NAMESPACE_MAP = {
        "EMMA": "eMMA",
        "InkML": "inkML",
        "VML": "vml",
    }

    def _map_enum_to_cpp_namespace(self, enum_type: str) -> Optional[str]:
        """Map a .NET enum type to C++ namespace."""
        parts = enum_type.split('.')

        # Skip "DocumentFormat.OpenXml" prefix
        if len(parts) >= 3 and parts[0] == "DocumentFormat" and parts[1] == "OpenXml":
            parts = parts[2:]  # Remove prefix

        if not parts:
            return None

        # Build namespace path from remaining parts (excluding the enum name at the end)
        ns_parts = parts[:-1]  # Exclude the enum name (e.g., "VerticalMergeRevisionValues")

        if not ns_parts:
            return "openxml"

        # Convert to C++ namespace style
        cpp_parts = []
        for part in ns_parts:
            # Check special mappings first
            if part in self._NAMESPACE_MAP:
                cpp_parts.append(self._NAMESPACE_MAP[part])
            elif part and part[0].isupper():
                # Convert PascalCase to camelCase for namespace
                cpp_parts.append(part[0].lower() + part[1:])
            else:
                cpp_parts.append(part)

        return "openxml::" + "::".join(cpp_parts)

    def _collect_impl_includes(self, schema_type: SchemaType, cpp_namespace: str) -> List[str]:
        """Collect includes needed for implementation."""
        includes = set()

        # Include child element headers for factory methods
        for child in schema_type.children:
            child_class = self.context.find_class_name(child.name, fully_qualified=False)
            # Use qname.prefix for the element's actual namespace
            child_ns = self.context.loader.get_cpp_namespace(child.name.qname.prefix)
            child_path = child_ns.replace("::", "/")
            includes.add(f"{child_path}/{child_class}.hpp")

        return sorted(includes)

    # =========================================================================
    # Code Generation Helpers
    # =========================================================================

    def _get_base_class_name(self, schema_type: SchemaType, cpp_namespace: str) -> str:
        """Get the full base class name with namespace if needed."""
        base = self.context.get_base_class(schema_type)

        # Core classes need openxml::core:: prefix
        core_classes = {
            "OpenXmlCompositeElement", "OpenXmlLeafElement",
            "OpenXmlLeafTextElement", "OpenXmlElement"
        }
        if base in core_classes:
            return f"openxml::core::{base}"

        # For derived types, base class is in the same namespace.
        # Use fully-qualified name for clarity and to avoid potential ADL issues.
        if cpp_namespace:
            return f"{cpp_namespace}::{base}"
        return base

    def _write_other_ns_forward_declarations(self, w: CppWriter, schema_type: SchemaType,
                                              cpp_namespace: str) -> None:
        """Write forward declarations for child types in OTHER namespaces."""
        if schema_type.is_leaf:
            return

        # Collect children in other namespaces
        other_ns_classes = {}  # namespace -> set of classes

        for child in schema_type.children:
            child_ns = self.context.loader.get_cpp_namespace(child.name.qname.prefix)
            child_class = self.context.find_class_name(child.name, fully_qualified=False)

            if child_ns != cpp_namespace:
                if child_ns not in other_ns_classes:
                    other_ns_classes[child_ns] = set()
                other_ns_classes[child_ns].add(child_class)

        # Forward declare classes in other namespaces
        for ns in sorted(other_ns_classes.keys()):
            w.write(f"namespace {ns} {{ ")
            for child_class in sorted(other_ns_classes[ns]):
                w.write(f"class {child_class}; ")
            w.writeln("}")

        if other_ns_classes:
            w.newline()

    def _write_same_ns_forward_declarations(self, w: CppWriter, schema_type: SchemaType,
                                            cpp_namespace: str) -> None:
        """Write forward declarations for child types in SAME namespace."""
        if schema_type.is_leaf:
            return

        same_ns_classes = set()

        for child in schema_type.children:
            child_ns = self.context.loader.get_cpp_namespace(child.name.qname.prefix)
            child_class = self.context.find_class_name(child.name, fully_qualified=False)

            if child_ns == cpp_namespace:
                same_ns_classes.add(child_class)

        # Forward declare classes in same namespace
        for child_class in sorted(same_ns_classes):
            w.writeln(f"class {child_class};")

        if same_ns_classes:
            w.newline()

    def _write_class_doc(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write class documentation."""
        summary = schema_type.summary or f"Defines the {schema_type.class_name} class."

        # Add version info
        if schema_type.version != OfficeVersion.Office2007:
            summary += f"\n\nThis class is available in {schema_type.version.value} and above."

        # Add element info
        if not schema_type.name.qname.is_empty:
            summary += f"\n\nWhen serialized as XML, the element name is {schema_type.name.qname}."

        w.write_doc_comment(summary)

    def _write_type_identity(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write static type identity members."""
        w.write_brief_comment("Element local name")
        w.write_static_constexpr("kLocalName", "std::string_view",
                                 f'"{schema_type.name.qname.name}"')

        # Get namespace URI
        ns_info = self.context.loader.get_namespace_info(schema_type.name.qname.prefix)
        ns_uri = ns_info.uri if ns_info else ""

        w.write_brief_comment("Element namespace URI")
        w.write_static_constexpr("kNamespaceUri", "std::string_view", f'"{ns_uri}"')

        w.write_brief_comment("Element namespace prefix")
        w.write_static_constexpr("kPrefix", "std::string_view",
                                 f'"{schema_type.name.qname.prefix}"')

    def _write_constructors(self, w: CppWriter, schema_type: SchemaType, cpp_namespace: str) -> None:
        """Write constructors."""
        cls = schema_type.class_name
        X = "OPENXML_GENERATED_API "
        visibility = "protected" if schema_type.is_abstract else "public"

        # Default constructor
        w.write_doc_comment(f"Constructs a new {cls} instance.")
        w.writeln(f"{X}{cls}();")

        # Text constructor for leaf text elements
        if schema_type.is_leaf_text:
            w.newline()
            w.write_doc_comment(f"Constructs a new {cls} with text content.",
                               params={"text": "Initial text content"})
            w.writeln(f"{X}explicit {cls}(std::string_view text);")

        # Child elements constructor for composite elements
        if not schema_type.is_leaf:
            w.newline()
            w.write_doc_comment(f"Constructs a new {cls} with child elements.",
                               params={"children": "Child elements to add"})
            w.writeln(f"{X}explicit {cls}(std::vector<std::unique_ptr<openxml::core::OpenXmlElement>> children);")

        # Destructor
        w.newline()
        w.writeln(f"{X}~{cls}() override;")

        # Delete copy, allow move
        w.newline()
        w.writeln(f"{cls}(const {cls}&) = delete;")
        w.writeln(f"{cls}& operator=(const {cls}&) = delete;")
        needs_mingw_move = (cpp_namespace, cls) in MINGW_DLL_MOVE_CONSTRUCTORS
        if needs_mingw_move:
            w.writeln(MINGW_DLL_MOVE_GUARD)
            w.writeln(f"{X}{cls}({cls}&&) noexcept;")
            w.writeln("#else")
        w.writeln(f"{cls}({cls}&&) = default;")
        if needs_mingw_move:
            w.writeln("#endif")
        w.writeln(f"{cls}& operator=({cls}&&) = default;")

    def _write_clone_method(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write clone method declaration."""
        if schema_type.is_abstract:
            return

        w.write_doc_comment("Creates a deep copy of this element.",
                           returns="Unique pointer to the cloned element")
        w.writeln("[[nodiscard]] OPENXML_GENERATED_API auto Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> override;")

    def _write_element_identity(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write element identity methods."""
        # GetLocalName/GetNamespaceUri/GetPrefix: header-inline bodies.
        # They return constexpr statics declared right above, so the inline
        # definition is trivial; being inline, devirtualized consumer calls
        # resolve locally and cost zero DLL export budget.
        w.write_doc_comment("Gets the local name of this element.",
                           returns="Element local name")
        w.writeln("[[nodiscard]] auto GetLocalName() const -> std::string_view override { return kLocalName; }")
        w.newline()

        w.write_doc_comment("Gets the namespace URI of this element.",
                           returns="Namespace URI")
        w.writeln("[[nodiscard]] auto GetNamespaceUri() const -> std::string_view override { return kNamespaceUri; }")
        w.newline()

        w.write_doc_comment("Gets the namespace prefix of this element.",
                           returns="Namespace prefix")
        w.writeln("[[nodiscard]] auto GetPrefix() const -> std::string_view override { return kPrefix; }")
        w.newline()

        w.write_doc_comment("Gets the element metadata.",
                           returns="Element metadata reference")
        w.writeln("[[nodiscard]] OPENXML_GENERATED_API auto GetMetadata() const -> const openxml::metadata::ElementMetadata& override;")

    def _write_text_methods(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write text manipulation methods for leaf text elements."""
        w.writeln("// ===== Text Content Methods =====")
        w.newline()

        w.write_doc_comment("Gets the text content of this element.",
                           returns="Text content")
        w.writeln("[[nodiscard]] auto GetText() const -> std::string_view;")
        w.newline()

        w.write_doc_comment("Sets the text content of this element.",
                           params={"text": "New text content"})
        w.writeln("void SetText(std::string_view text);")
        w.newline()

        w.write_doc_comment("Appends text to the existing content.",
                           params={"text": "Text to append"})
        w.writeln("void AppendText(std::string_view text);")
        w.newline()

        w.write_doc_comment("Clears the text content.")
        w.writeln("void ClearText();")
        w.newline()

        w.write_doc_comment("Checks if the text content is empty.",
                           returns="True if empty")
        w.writeln("[[nodiscard]] auto IsEmpty() const -> bool;")

    def _write_attribute_accessors(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write attribute getter/setter declarations."""
        X = "OPENXML_GENERATED_API "
        w.writeln("// ===== Attribute Accessors =====")
        w.write_access_specifier("private")
        w.write_brief_comment("Typed attribute write behind OpenXmlElement::SetAttribute (known names update typed members; others fall back to extended attributes). Reached through ElementMetadata::setAttribute rather than a virtual override, so consumers that emit this class's vtable locally (SDK-in-a-DLL) never reference an unexported symbol.")
        w.writeln("void SetAttributeTyped(std::string_view name, std::string_view value);")
        w.writeln(f"friend void OpenXmlSetTypedAttribute({schema_type.class_name}& self, std::string_view name, std::string_view value);")
        w.newline()
        w.write_access_specifier("public")
        w.newline()

        for attr in schema_type.attributes:
            cpp_type = self.context.get_cpp_type(attr.type)
            prop_name = sanitize_property_name(attr.property_name)

            # Getter
            doc = attr.property_comments or f"Gets the {prop_name} attribute."
            if attr.version != OfficeVersion.Office2007:
                doc += f" Available in {attr.version.value} and later."
            w.write_doc_comment(doc, returns=f"The {prop_name} value")
            if cpp_type == "std::optional<uint32_t>":
                member = self._to_member_name(prop_name)
                w.writeln(f"[[nodiscard]] auto Get{prop_name}() const -> {cpp_type} {{ return {member}; }}")
            else:
                w.writeln(f"[[nodiscard]] {X}auto Get{prop_name}() const -> {cpp_type};")
            w.newline()

            # Setter
            w.write_doc_comment(f"Sets the {prop_name} attribute.",
                               params={"value": f"The {prop_name} value"})
            w.writeln(f"{X}void Set{prop_name}({cpp_type} value);")
            w.newline()

    def _write_protected_members(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write protected members."""
        # Protected virtuals carry export macros: consumers that subclass
        # generated classes (test fixtures, custom elements) invoke them via
        # qualified calls that devirtualize into direct links.
        X = "OPENXML_GENERATED_API "
        # CopyAttributesTo: copies THIS class's own attribute members to another
        # instance of the same type and recurses up the inheritance chain by
        # calling Base::CopyAttributesTo. Always generated (even for classes
        # with no own attributes, and for abstract bases) so any derived Clone()
        # can faithfully copy inherited attributes -- the pre-Phase-5 Clone()
        # only copied the current class's own attributes, silently dropping all
        # inherited attributes (808 derived classes inherited 1589 base
        # attributes that were lost on every Clone).
        w.write_brief_comment(
            "Copy this element's own attribute members (and recurse into the "
            "generated base class chain) to another instance. Used by Clone().")
        w.writeln(f"void CopyAttributesTo({schema_type.class_name}& other) const;")
        w.newline()

        # LoadFromXmlNode for non-abstract classes OR abstract classes with attributes
        # (Abstract classes with attributes need LoadFromXmlNode so derived classes can call it)
        if not schema_type.is_abstract or schema_type.attributes:
            w.write_brief_comment("Load element from XML node")
            w.writeln(f"{X}void LoadFromXmlNode(const void* node) override;")

        # Add attribute serialization methods if element has attributes
        if schema_type.attributes:
            if not schema_type.is_abstract or schema_type.attributes:
                w.newline()
            # GetAttributeNames: header-inline (reads only private members
            # declared below; being inline, devirtualized consumer calls
            # resolve locally and cost zero DLL export budget -- frees the
            # slots SetAttribute needs).
            w.write_brief_comment("Get all attribute names for XML serialization")
            w.writeln("[[nodiscard]] auto GetAttributeNames() const -> std::vector<std::string> override {")
            w.indent()
            w.writeln("std::vector<std::string> names;")
            for attr in schema_type.attributes:
                attr_name = attr.qname.name
                xml_attr_name = f"{attr.qname.prefix}:{attr_name}" if attr.qname.prefix else attr_name
                member = self._to_member_name(sanitize_property_name(attr.property_name))
                cpp_type = self.context.get_cpp_type(attr.type)
                if cpp_type.startswith("std::vector<"):
                    w.writeln(f'if (!{member}.empty()) names.push_back("{xml_attr_name}");')
                elif cpp_type.startswith("std::optional<"):
                    w.writeln(f'if ({member}.has_value()) names.push_back("{xml_attr_name}");')
                else:
                    w.writeln(f'names.push_back("{xml_attr_name}");')
            w.writeln("return names;")
            w.dedent()
            w.writeln("}")
            w.newline()
            w.write_brief_comment("Get attribute value by name for XML serialization")
            w.writeln(f"[[nodiscard]] {X}auto GetAttribute(std::string_view name) const -> std::string_view override;")
            w.newline()

            w.write_brief_comment("Serialize typed schema attributes directly into out (serialization hot path)")
            w.writeln(f"{X}void SerializeAttributesTo(std::string& out) const override;")

    def _write_private_members(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write private member declarations."""
        # Attribute storage
        for attr in schema_type.attributes:
            cpp_type = self.context.get_cpp_type(attr.type)
            member_name = self._to_member_name(sanitize_property_name(attr.property_name))
            w.writeln(f"{cpp_type} {member_name};")

        # Text storage for leaf text elements
        # NOTE: Don't add text_ here - it's inherited from OpenXmlLeafTextElement base class
        # The base class already provides text_, GetText(), SetText(), GetInnerXml() etc.

    def _to_member_name(self, property_name: str) -> str:
        """Convert property name to member variable name."""
        # Convert PascalCase to snake_case with trailing underscore
        result = []
        for i, c in enumerate(property_name):
            if c.isupper() and i > 0:
                result.append('_')
            result.append(c.lower())
        return ''.join(result) + '_'

    # =========================================================================
    # Source File Implementations
    # =========================================================================

    def _write_static_definitions(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write static member definitions including metadata."""
        if schema_type.is_abstract:
            return

        cls = schema_type.class_name

        # Get namespace info
        ns_info = self.context.loader.get_namespace_info(schema_type.name.qname.prefix)
        ns_uri = ns_info.uri if ns_info else ""

        w.writeln("// ===== Static Metadata =====")
        w.newline()

        # Anonymous namespace for static metadata
        w.writeln("namespace {")
        w.newline()

        # Generate valid children array
        if schema_type.children:
            w.writeln(f"// Valid child elements for {cls}")
            w.writeln(f"constexpr openxml::metadata::TypedQName kValidChildren_{cls}[] = {{")
            w.indent()
            for child in schema_type.children:
                child_ns_info = self.context.loader.get_namespace_info(child.name.qname.prefix)
                child_ns_uri = child_ns_info.uri if child_ns_info else ""
                type_name = child.name.type.name if child.name.type else ""
                w.writeln(f'{{"{type_name}", {{"{child.name.qname.prefix}", "{child.name.qname.name}", "{child_ns_uri}"}}}},')
            w.dedent()
            w.writeln("};")
            w.newline()

        # Generate valid attributes array
        if schema_type.attributes:
            w.writeln(f"// Valid attributes for {cls}")
            w.writeln(f"constexpr openxml::metadata::AttributeMetadata kValidAttributes_{cls}[] = {{")
            w.indent()
            for attr in schema_type.attributes:
                attr_prefix = attr.qname.prefix or ""
                attr_name = attr.qname.name
                value_type = self._map_attr_type_to_enum(attr.type)
                # TODO: Determine required from validators if available
                required = "false"
                w.writeln(f'{{{{"{attr_prefix}", "{attr_name}"}}, openxml::metadata::AttributeValueType::{value_type}, {required}}},')
            w.dedent()
            w.writeln("};")
            w.newline()

        # Generate ElementMetadata
        type_name = schema_type.name.type.name if schema_type.name.type else ""
        elem_prefix = schema_type.name.qname.prefix
        elem_name = schema_type.name.qname.name
        category = self._get_element_category(schema_type)
        version = self._map_version_to_enum(schema_type.version)

        w.writeln(f"// Metadata for {cls}")
        w.writeln(f"constexpr openxml::metadata::ElementMetadata kMetadata_{cls} = {{")
        w.indent()
        w.writeln(f'.typeName = {{"{type_name}", {{"{elem_prefix}", "{elem_name}", "{ns_uri}"}}}},')
        w.writeln(f'.category = openxml::metadata::ElementCategory::{category},')
        w.writeln(f'.minVersion = openxml::metadata::OfficeVersion::{version},')
        if schema_type.children:
            w.writeln(f'.validChildren = kValidChildren_{cls},')
        else:
            w.writeln('.validChildren = {},')
        if schema_type.attributes:
            w.writeln(f'.validAttributes = kValidAttributes_{cls},')
        else:
            w.writeln('.validAttributes = {},')
        w.writeln(f'.description = "{schema_type.summary or ""}",')
        w.writeln(f'.cppClassName = "{cls}",')
        # Strict child ordering: the content model is a Sequence whose direct
        # Element particles cover the element type. Consumers may then reorder
        # children into schema order when serializing (an element like
        # w:settings is a strict sequence but its name does not end in "Pr",
        # so name heuristics cannot detect it).
        # Designators must follow ElementMetadata member order (setAttribute, then strictChildOrder).
        if schema_type.attributes:
            w.writeln(f".setAttribute = [](openxml::core::OpenXmlElement& self, std::string_view name, std::string_view value) {{ OpenXmlSetTypedAttribute(static_cast<{cls}&>(self), name, value); }},")
        w.writeln(f'.strictChildOrder = {"true" if self._is_strict_sequence(schema_type) else "false"},')
        w.dedent()
        w.writeln(f'.cppType = {cls}::kCppType,')
        w.writeln("};")
        w.newline()

        w.writeln("}  // namespace")

    def _map_attr_type_to_enum(self, attr_type: str) -> str:
        """Map attribute type to AttributeValueType enum."""
        type_map = {
            "StringValue": "String",
            "string": "String",
            "Int32Value": "Integer",
            "IntegerValue": "Integer",
            "int": "Integer",
            "Int64Value": "Long",
            "long": "Long",
            "UInt32Value": "UInteger",
            "UnsignedIntegerValue": "UInteger",
            "BooleanValue": "Boolean",
            "bool": "Boolean",
            "OnOffValue": "Boolean",
            "TrueFalseValue": "Boolean",
            "TrueFalseBlankValue": "Boolean",
            "HexBinaryValue": "HexBinary",
            "Base64BinaryValue": "Base64",
            "DateTimeValue": "DateTime",
            "DoubleValue": "Double",
            "FloatValue": "Double",
        }
        # Check for enum types
        if "EnumValue<" in attr_type:
            return "Enum"
        if "ListValue<" in attr_type:
            return "List"
        return type_map.get(attr_type, "String")

    def _get_element_category(self, schema_type: SchemaType) -> str:
        """Get element category for metadata."""
        if schema_type.is_leaf:
            return "Leaf"
        # Check if it's a part root (has no parent type)
        if not schema_type.is_derived:
            return "PartRoot"
        return "Composite"

    def _map_version_to_enum(self, version: OfficeVersion) -> str:
        """Map OfficeVersion to C++ enum name."""
        return version.value  # Office2007, Office2010, etc.

    def _write_constructor_impls(self, w: CppWriter, schema_type: SchemaType, cpp_namespace: str) -> None:
        """Write constructor implementations."""
        cls = schema_type.class_name
        base = self._get_base_class_name(schema_type, "")

        # Default constructor
        w.writeln(f"{cls}::{cls}()")
        w.writeln(f"    : {base.split('::')[-1]}() {{")
        w.writeln("}")
        w.newline()

        # Text constructor - pass to base class
        if schema_type.is_leaf_text:
            w.writeln(f"{cls}::{cls}(std::string_view text)")
            w.writeln(f"    : {base.split('::')[-1]}(text) {{")
            w.writeln("}")
            w.newline()

        # Children constructor
        if not schema_type.is_leaf:
            w.writeln(f"{cls}::{cls}(std::vector<std::unique_ptr<openxml::core::OpenXmlElement>> children)")
            w.writeln(f"    : {base.split('::')[-1]}() {{")
            w.indent()
            w.writeln("for (auto& child : children) {")
            w.indent()
            w.writeln("AppendChild(std::move(child));")
            w.dedent()
            w.writeln("}")
            w.dedent()
            w.writeln("}")
            w.newline()

        # Destructor
        w.writeln(f"{cls}::~{cls}() = default;")
        if (cpp_namespace, cls) in MINGW_DLL_MOVE_CONSTRUCTORS:
            w.newline()
            w.writeln(MINGW_DLL_MOVE_GUARD)
            w.writeln(f"{cls}::{cls}({cls}&&) noexcept = default;")
            w.writeln("#endif")

    def _write_clone_impl(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write clone implementation."""
        if schema_type.is_abstract:
            return

        cls = schema_type.class_name
        w.writeln(f"auto {cls}::Clone() const -> std::unique_ptr<openxml::core::OpenXmlElement> {{")
        w.indent()
        w.writeln(f"auto clone = std::make_unique<{cls}>();")

        # Copy own + inherited attributes via the CopyAttributesTo chain. This
        # fixes the Phase 5 inherited-attribute loss: previously only this
        # class's own attributes were copied, so derived classes (808 of them)
        # dropped every attribute inherited from a generated base on each Clone.
        w.writeln("CopyAttributesTo(*clone);")

        # Copy text for leaf text - use base class method
        if schema_type.is_leaf_text:
            w.writeln("clone->SetText(GetText());")

        # Clone children for composite
        if not schema_type.is_leaf:
            w.writeln("// Clone children")
            w.writeln("for (const auto& child : GetChildren()) {")
            w.indent()
            w.writeln("clone->AppendChild(child->Clone());")
            w.dedent()
            w.writeln("}")

        # Copy MC attributes, extended (preserved) attributes, and namespace
        # declarations so a Clone() is a faithful copy even when the caller
        # invokes Clone() directly rather than CloneNode() (which already did
        # this). Idempotent with CloneNode's own CopyBaseMetadataTo call.
        w.writeln("CopyBaseMetadataTo(*clone);")

        w.writeln("return clone;")
        w.dedent()
        w.writeln("}")

    def _write_copy_attributes_impl(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write CopyAttributesTo implementation.

        Copies this class's own attribute members to ``other`` and, when the
        base class is another generated schema class, recurses via
        ``Base::CopyAttributesTo(other)`` so the full inheritance chain is
        covered. ``other`` is the most-derived type; it binds to the base
        subobject for the recursive call. Always generated, including for
        abstract bases, so derived classes can call into the chain.
        """
        cls = schema_type.class_name
        base = self.context.get_base_class(schema_type)
        cpp_base_classes = {
            "OpenXmlCompositeElement",
            "OpenXmlLeafElement",
            "OpenXmlLeafTextElement",
            "OpenXmlElement",
            "OpenXmlPartRootElement",
        }
        has_generated_base = bool(base) and base not in cpp_base_classes

        w.writeln(f"void {cls}::CopyAttributesTo({cls}& other) const {{")
        w.indent()
        if has_generated_base:
            # Recurse up the chain; ``other`` (cls&) binds to the base&
            # parameter of Base::CopyAttributesTo. Same-namespace base, matching
            # the existing LoadFromXmlNode base-call convention.
            w.writeln(f"{base}::CopyAttributesTo(other);")
        for attr in schema_type.attributes:
            member = self._to_member_name(sanitize_property_name(attr.property_name))
            w.writeln(f"other.{member} = {member};")
        w.dedent()
        w.writeln("}")

    def _write_element_identity_impls(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write GetLocalName, GetNamespaceUri, GetPrefix, and GetMetadata implementations."""
        cls = schema_type.class_name

        # GetLocalName/GetNamespaceUri/GetPrefix are header-inline now.

        w.writeln(f"auto {cls}::GetMetadata() const -> const openxml::metadata::ElementMetadata& {{")
        w.writeln(f"    return kMetadata_{cls};")
        w.writeln("}")

    def _write_load_from_xml_impl(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write LoadFromXmlNode implementation."""
        cls = schema_type.class_name

        w.writeln(f"void {cls}::LoadFromXmlNode(const void* node) {{")
        w.indent()
        w.writeln("if (!node) return;")
        w.newline()
        w.writeln("auto* xmlNode = static_cast<const pugi::xml_node*>(node);")
        w.newline()

        # Check if we should call base class LoadFromXmlNode
        # For classes with no attributes but have a base class, we should call base class
        # (Base classes with attributes will have their own LoadFromXmlNode generated)
        should_call_base_load = False
        actual_base_class = None
        if not schema_type.attributes:
            # Get the actual C++ base class (may differ from schema_type.base_class)
            actual_base_class = self.context.get_base_class(schema_type)

            # Check if base class is not a C++ infrastructure base class
            # (these are C++ base classes from core/, not generated schema classes)
            cpp_base_classes = {
                "OpenXmlCompositeElement",
                "OpenXmlLeafElement",
                "OpenXmlLeafTextElement",
                "OpenXmlElement",
                "OpenXmlPartRootElement",  # Used by Part root elements
            }
            if actual_base_class and actual_base_class not in cpp_base_classes:
                should_call_base_load = True

        # Load attributes - either from current class or base class
        if schema_type.attributes:
            # Single pass over the pugi attribute chain with name dispatch,
            # replacing one xmlNode->attribute("name") linear scan per
            # attribute. O(k) chain walks instead of O(k^2) for elements with
            # k attributes. Typed accessors (as_int/as_string/...) are kept, so
            # there is no parse-path behavior change vs. the old per-attr form.
            w.writeln("// Load attributes -- single pass over the attribute chain")
            w.writeln("for (pugi::xml_attribute _attr = xmlNode->first_attribute(); _attr; _attr = _attr.next_attribute()) {")
            w.indent()
            w.writeln("const std::string_view _name(_attr.name());")
            for attr in schema_type.attributes:
                prop_name = sanitize_property_name(attr.property_name)
                member_name = self._to_member_name(prop_name)
                attr_name = attr.qname.name

                # Read attributes using the same qualified name shape used by
                # generated serialization (e.g. w:val, a:dirty, r:id).
                if attr.qname.prefix:
                    attr_full_name = f"{attr.qname.prefix}:{attr_name}"
                else:
                    attr_full_name = attr_name

                # Get the actual C++ type for this attribute
                cpp_type = self.context.get_cpp_type(attr.type)

                w.writeln(f'if (_name == "{attr_full_name}") {{')
                w.indent()

                # Parse list attributes (ListValue<T> -> std::vector<std::optional<X>>).
                # Values are whitespace-separated in OOXML (e.g. sqref="A1 B2 C3").
                # Bad tokens are skipped (no-throw); full raw retention for unknown
                # enum tokens is layered in via extendedAttributes_ (E5).
                if cpp_type.startswith("std::vector<"):
                    inner = cpp_type[len("std::vector<"):-1]  # e.g. std::optional<std::string>
                    w.writeln(f"{member_name}.clear();")
                    w.writeln('std::string raw = _attr.as_string();')
                    w.writeln('bool hasUnparsedToken = false;  // E5: track dropped tokens')
                    w.writeln('std::istringstream iss(raw);')
                    w.writeln('std::string tok;')
                    w.writeln('while (iss >> tok) {')
                    w.indent()
                    self._emit_vector_token_from_string(w, inner, member_name)
                    w.dedent()
                    w.writeln('}')
                    # E5: when any token was dropped, preserve the FULL raw value via
                    # extendedAttributes_ so it round-trips losslessly.
                    w.writeln(f'if (hasUnparsedToken) {{ SetExtendedAttribute("{attr_full_name}", raw); }}')
                elif cpp_type == "std::optional<bool>" or cpp_type == "bool":
                    w.writeln(f"// Parse bool attribute")
                    w.writeln(f"std::string val = _attr.as_string();")
                    w.writeln(f"{member_name} = (val == \"1\" || val == \"true\" || val == \"on\");")
                elif cpp_type in ("int", "std::optional<int>", "int8_t", "std::optional<int8_t>",
                                  "int16_t", "std::optional<int16_t>", "int32_t", "std::optional<int32_t>"):
                    w.writeln(f"{member_name} = _attr.as_int();")
                elif cpp_type in ("int64_t", "std::optional<int64_t>"):
                    w.writeln(f"{member_name} = _attr.as_llong();")
                elif cpp_type in ("uint8_t", "std::optional<uint8_t>",
                                  "uint16_t", "std::optional<uint16_t>", "uint32_t", "std::optional<uint32_t>"):
                    w.writeln(f"{member_name} = _attr.as_uint();")
                elif cpp_type in ("uint64_t", "std::optional<uint64_t>"):
                    w.writeln(f"{member_name} = _attr.as_ullong();")
                elif cpp_type in ("float", "std::optional<float>"):
                    w.writeln(f"{member_name} = static_cast<float>(_attr.as_double());")
                elif cpp_type in ("double", "std::optional<double>"):
                    w.writeln(f"{member_name} = _attr.as_double();")
                elif cpp_type == "std::optional<std::string>" or cpp_type == "std::string":
                    w.writeln(f"{member_name} = _attr.as_string();")
                else:
                    # For enum types, use Parse function
                    # If we reach here and it's an optional type, it must be an enum
                    builtin_optionals = {
                        "std::optional<std::string>", "std::optional<bool>",
                        "std::optional<int>", "std::optional<int8_t>", "std::optional<int16_t>",
                        "std::optional<int32_t>", "std::optional<int64_t>",
                        "std::optional<uint8_t>", "std::optional<uint16_t>",
                        "std::optional<uint32_t>", "std::optional<uint64_t>",
                        "std::optional<double>", "std::optional<float>",
                        "std::optional<std::optional<bool>>"  # TrueFalseBlankValue
                    }
                    if (cpp_type.startswith("std::optional<") and cpp_type.endswith(">")
                        and cpp_type not in builtin_optionals):
                        # Extract enum type: std::optional<namespace::EnumType> -> namespace::EnumType
                        enum_type = cpp_type[14:-1]  # Remove "std::optional<" and ">"
                        type_parts = enum_type.split("::")
                        enum_name = type_parts[-1] if type_parts else enum_type
                        enum_namespace = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
                        parse_func = f"{enum_namespace}::Parse{enum_name}" if enum_namespace else f"Parse{enum_name}"

                        w.writeln(f"// Parse enum attribute")
                        w.writeln(f"auto parsed = {parse_func}(_attr.as_string());")
                        w.writeln(f"if (parsed) {{")
                        w.indent()
                        w.writeln(f"{member_name} = parsed;")
                        w.dedent()
                        w.writeln("} else {")
                        w.indent()
                        # E5: preserve an unrecognized enum value as raw so it
                        # round-trips losslessly (member stays empty; the raw is
                        # served by GetAttribute and re-serialized).
                        w.writeln(f'SetExtendedAttribute("{attr_full_name}", _attr.as_string());')
                        w.dedent()
                        w.writeln("}")
                    else:
                        # Fallback to string for unknown types
                        w.writeln(f"{member_name} = _attr.as_string();")

                w.dedent()
                w.writeln("}")
            w.dedent()
            w.writeln("}")
            w.newline()
        elif should_call_base_load and actual_base_class:
            # No attributes in current class, but base class may have attributes
            # Call base class LoadFromXmlNode to load inherited attributes
            w.writeln("// Load inherited attributes from base class")
            w.writeln(f"{actual_base_class}::LoadFromXmlNode(node);")
            w.newline()

        # Load text content for leaf text elements
        if schema_type.is_leaf_text:
            w.writeln("// Load text content")
            w.writeln("SetText(xmlNode->text().as_string());")
        # Note: Child elements are loaded by XmlReader, not here
        # This avoids duplicate loading since XmlReader already handles children recursively

        w.dedent()
        w.writeln("}")

    def _write_text_method_impls(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write text method implementations."""
        cls = schema_type.class_name

        w.writeln(f"auto {cls}::GetText() const -> std::string_view {{")
        w.writeln("    return text_;")
        w.writeln("}")
        w.newline()

        w.writeln(f"void {cls}::SetText(std::string_view text) {{")
        w.writeln("    text_ = text;")
        w.writeln("}")
        w.newline()

        w.writeln(f"void {cls}::AppendText(std::string_view text) {{")
        w.writeln("    text_ += text;")
        w.writeln("}")
        w.newline()

        w.writeln(f"void {cls}::ClearText() {{")
        w.writeln("    text_.clear();")
        w.writeln("}")
        w.newline()

        w.writeln(f"auto {cls}::IsEmpty() const -> bool {{")
        w.writeln("    return text_.empty();")
        w.writeln("}")

    def _write_attribute_impls(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write attribute accessor implementations."""
        cls = schema_type.class_name

        for attr in schema_type.attributes:
            cpp_type = self.context.get_cpp_type(attr.type)
            prop = sanitize_property_name(attr.property_name)
            member = self._to_member_name(prop)

            # The qualified XML attribute name (matches LoadFromXmlNode/GetAttribute).
            if attr.qname.prefix:
                xml_attr_name = f"{attr.qname.prefix}:{attr.qname.name}"
            else:
                xml_attr_name = attr.qname.name

            # Whether this attribute can carry a preserved raw value (E5). Only
            # enum and list-of-enum/numeric attributes ever store raw in
            # extendedAttributes_ on parse failure; a setter must clear it so the
            # new typed value is not shadowed by a stale raw on serialization.
            is_raw_retaining = cpp_type.startswith("std::vector<") or (
                cpp_type.startswith("std::optional<") and not cpp_type.startswith(
                    ("std::optional<std::string>", "std::optional<bool>",
                     "std::optional<int", "std::optional<uint", "std::optional<double>",
                     "std::optional<float>", "std::optional<std::optional<bool>>"))
            )

            # Getter
            if cpp_type != "std::optional<uint32_t>":
                w.writeln(f"auto {cls}::Get{prop}() const -> {cpp_type} {{")
                w.writeln(f"    return {member};")
                w.writeln("}")
                w.newline()

            # Setter
            w.writeln(f"void {cls}::Set{prop}({cpp_type} value) {{")
            w.writeln(f"    {member} = std::move(value);")
            if is_raw_retaining:
                w.writeln(f'    ClearExtendedAttribute("{xml_attr_name}");  // E5: drop stale raw')
            # Propagate to owning Part so in-place edits on an opened document
            # mark it dirty and the next Save persists the change. No-op when
            # the tree is detached or while a PartDirtySuppress guard is active
            # (during XML parse / load).
            w.writeln("    MarkPartDirty();")
            w.writeln("}")
            w.newline()

    def _write_set_attribute_impl(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write SetAttributeTyped(name, value) -- the typed write path symmetric
        with GetAttribute -- plus the hidden-friend thunk that ElementMetadata
        points at. Parses `value` into the typed member for each known
        attribute; unknown names fall through to the base (extended attrs).
        Type branches mirror LoadFromXmlNode so parsing semantics match
        document loading exactly."""
        cls = schema_type.class_name
        w.writeln(f"void {cls}::SetAttributeTyped(std::string_view name, std::string_view value) {{")
        w.indent()
        for attr in schema_type.attributes:
            attr_name = attr.qname.name
            xml_attr_name = f"{attr.qname.prefix}:{attr_name}" if attr.qname.prefix else attr_name
            member = self._to_member_name(sanitize_property_name(attr.property_name))
            cpp_type = self.context.get_cpp_type(attr.type)

            w.writeln(f'if (name == "{xml_attr_name}") {{')
            w.indent()
            if cpp_type.startswith("std::vector<"):
                inner = cpp_type[len("std::vector<"):-1]
                w.writeln(f"{member}.clear();")
                w.writeln('std::string raw(value);')
                w.writeln('bool hasUnparsedToken = false;  // referenced by helper on bad tokens')
                w.writeln('std::istringstream iss(raw);')
                w.writeln('std::string tok;')
                w.writeln('while (iss >> tok) {')
                w.indent()
                self._emit_vector_token_from_string(w, inner, member)
                w.dedent()
                w.writeln('}')
                w.writeln('(void)hasUnparsedToken;')
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            elif cpp_type == "std::optional<bool>" or cpp_type == "bool":
                w.writeln(f"{member} = (value == \"1\" || value == \"true\" || value == \"on\");")
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            elif cpp_type == "std::optional<std::optional<bool>>":
                w.writeln(f"{member} = value.empty() ? std::nullopt : std::optional<std::optional<bool>>(value == \"true\");")
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            elif cpp_type in ("int", "std::optional<int>", "int8_t", "std::optional<int8_t>",
                              "int16_t", "std::optional<int16_t>", "int32_t", "std::optional<int32_t>",
                              "int64_t", "std::optional<int64_t>",
                              "uint8_t", "std::optional<uint8_t>", "uint16_t", "std::optional<uint16_t>",
                              "uint32_t", "std::optional<uint32_t>", "uint64_t", "std::optional<uint64_t>"):
                w.writeln(f"{member} = static_cast<{cpp_type.replace('std::optional<','').rstrip('>') if cpp_type.startswith('std::optional<') else cpp_type}>(std::stoll(std::string(value)));")
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            elif cpp_type in ("double", "std::optional<double>", "float", "std::optional<float>"):
                w.writeln(f"{member} = static_cast<{cpp_type.replace('std::optional<','').rstrip('>') if cpp_type.startswith('std::optional<') else cpp_type}>(std::stod(std::string(value)));")
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            elif cpp_type == "std::optional<std::string>" or cpp_type == "std::string":
                w.writeln(f"{member} = std::string(value);")
                w.writeln(f'ClearExtendedAttribute("{xml_attr_name}");')
            else:
                builtin_optionals = {
                    "std::optional<std::string>", "std::optional<bool>",
                    "std::optional<int>", "std::optional<int8_t>", "std::optional<int16_t>",
                    "std::optional<int32_t>", "std::optional<int64_t>",
                    "std::optional<uint8_t>", "std::optional<uint16_t>",
                    "std::optional<uint32_t>", "std::optional<uint64_t>",
                    "std::optional<double>", "std::optional<float>",
                    "std::optional<std::optional<bool>>",
                }
                if (cpp_type.startswith("std::optional<") and cpp_type.endswith(">")
                        and cpp_type not in builtin_optionals):
                    enum_type = cpp_type[14:-1]
                    type_parts = enum_type.split("::")
                    enum_name = type_parts[-1] if type_parts else enum_type
                    enum_namespace = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
                    parse_func = f"{enum_namespace}::Parse{enum_name}" if enum_namespace else f"Parse{enum_name}"
                    w.writeln(f"auto parsed = {parse_func}(value);")
                    w.writeln("if (parsed) {")
                    w.indent()
                    w.writeln(f"{member} = parsed;")
                    w.dedent()
                    w.writeln("} else {")
                    w.indent()
                    w.writeln(f'SetExtendedAttribute("{xml_attr_name}", std::string(value));')
                    w.dedent()
                    w.writeln("}")
                else:
                    w.writeln(f'// unhandled type {cpp_type}: store as extended')
                    w.writeln(f'SetExtendedAttribute("{xml_attr_name}", std::string(value));')
            w.writeln("MarkPartDirty();")
            w.writeln("return;")
            w.dedent()
            w.writeln("}")
        # Unknown name: defer to base (stores as extended attribute)
        w.writeln("OpenXmlElement::SetAttributeCore(name, value);")
        w.dedent()
        w.writeln("}")
        w.newline()
        w.writeln(f"void OpenXmlSetTypedAttribute({cls}& self, std::string_view name, std::string_view value) {{")
        w.writeln("    self.SetAttributeTyped(name, value);")
        w.writeln("}")
        w.newline()

    def _write_attribute_serialization_impls(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write attribute serialization implementations (GetAttributeNames, GetAttribute)."""
        cls = schema_type.class_name

        # GetAttributeNames is header-inline now.

        # GetAttribute implementation
        w.writeln(f"auto {cls}::GetAttribute(std::string_view name) const -> std::string_view {{")
        w.indent()
        # Borrow stable fields and literals. Numeric and joined-list results
        # need storage owned by this element, keyed by the attribute name.
        for attr in schema_type.attributes:
            attr_name = attr.qname.name
            if attr.qname.prefix:
                xml_attr_name = f"{attr.qname.prefix}:{attr_name}"
            else:
                xml_attr_name = attr_name
            member = self._to_member_name(sanitize_property_name(attr.property_name))
            cpp_type = self.context.get_cpp_type(attr.type)

            w.writeln(f'if (name == "{xml_attr_name}") {{')
            w.indent()
            # Handle different types for conversion to string
            if cpp_type == "std::optional<std::string>":
                w.writeln(f"if ({member}.has_value()) {{ return *{member}; }}")
            elif cpp_type == "std::string":
                w.writeln(f"return {member};")
            elif cpp_type == "std::optional<bool>":
                _t, _f = self._bool_xml_literals(attr.type)
                w.writeln(f'if ({member}.has_value()) {{ return *{member} ? {_t} : {_f}; }}')
            elif cpp_type == "bool":
                _t, _f = self._bool_xml_literals(attr.type)
                w.writeln(f'return {member} ? {_t} : {_f};')
            elif cpp_type in ("std::optional<int>", "std::optional<int8_t>", "std::optional<int16_t>",
                             "std::optional<int32_t>", "std::optional<int64_t>",
                             "std::optional<uint8_t>", "std::optional<uint16_t>",
                             "std::optional<uint32_t>", "std::optional<uint64_t>"):
                w.writeln(f"if ({member}.has_value()) {{ return StoreFormattedAttribute(name, std::to_string(*{member})); }}")
            elif cpp_type in ("int", "int8_t", "int16_t", "int32_t", "int64_t",
                             "uint8_t", "uint16_t", "uint32_t", "uint64_t"):
                w.writeln(f"return StoreFormattedAttribute(name, std::to_string({member}));")
            elif cpp_type in ("std::optional<float>", "std::optional<double>"):
                w.writeln(f"if ({member}.has_value()) {{ return StoreFormattedAttribute(name, std::to_string(*{member})); }}")
            elif cpp_type in ("float", "double"):
                w.writeln(f"return StoreFormattedAttribute(name, std::to_string({member}));")
            elif cpp_type == "std::optional<std::optional<bool>>":
                # TrueFalseBlankValue - nested optional bool.
                # ST_TrueFalseBlank requires "true"/"false", not "1"/"0".
                w.writeln(f'if ({member}.has_value() && {member}.value().has_value()) {{ return **{member} ? "true" : "false"; }}')
            elif cpp_type.startswith("std::optional<"):
                # For enum types wrapped in optional
                enum_type = cpp_type[14:-1]  # Extract type from std::optional<Type>
                # Get namespace parts for ToString function
                type_parts = enum_type.split("::")
                enum_ns = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
                # The ToString function is in the same namespace as the enum, e.g. openxml::wordprocessing::ToString(EnumType)
                to_string_func = f"{enum_ns}::ToString" if enum_ns else "ToString"
                # E5: serve a preserved raw value (unrecognized enum) first.
                w.writeln(f'{{ const auto _raw = FindExtendedAttribute("{xml_attr_name}"); if (!_raw.empty()) {{ return _raw; }} }}')
                w.writeln(f"if ({member}.has_value()) {{ return {to_string_func}(*{member}); }}")
            elif cpp_type.startswith("std::vector<"):
                # List attribute (ListValue<T>) -> std::vector<std::optional<X>>.
                # Join engaged optionals with a single space; this is symmetric with
                # LoadFromXmlNode's whitespace split, so list attributes round-trip.
                inner = cpp_type[len("std::vector<"):-1]  # e.g. std::optional<std::string>
                # E5: when any token was dropped at load, the full raw is preserved
                # in extendedAttributes_ -- serve it so serialization is lossless.
                w.writeln(f'{{ const auto _raw = FindExtendedAttribute("{xml_attr_name}"); if (!_raw.empty()) {{ return _raw; }} }}')
                w.writeln(f"if (!{member}.empty()) {{")
                w.indent()
                w.writeln("std::string temp;")
                w.writeln(f"for (size_t i = 0; i < {member}.size(); ++i) {{")
                w.indent()
                w.writeln(f"if ({member}[i].has_value()) {{")
                w.indent()
                w.writeln('if (!temp.empty()) temp += " ";')
                self._emit_vector_token_to_string(w, inner, f"{member}[i].value()")
                w.dedent()
                w.writeln("}")
                w.dedent()
                w.writeln("}")
                w.writeln("return StoreFormattedAttribute(name, std::move(temp));")
                w.dedent()
                w.writeln("}")
            else:
                # Default: assume ToString function exists
                w.writeln(f"// TODO: Convert {cpp_type} to string")
            w.dedent()
            w.writeln("}")
        w.writeln("return {};")
        w.dedent()
        w.writeln("}")
        w.newline()

        # Typed write path symmetric with GetAttribute (Reflector round-trip).
        self._write_set_attribute_impl(w, schema_type)

    @staticmethod
    def _bool_xml_literals(schema_type: str) -> tuple[str, str]:
        """Return (true_literal, false_literal) for a boolean schema attribute.

        ST_TrueFalse / ST_TrueFalseBlank (VML; schema types TrueFalseValue /
        TrueFalseBlankValue) require lexical "true"/"false" (or "t"/"f") --
        "1"/"0" is rejected by the OOXML validator for them. ST_OnOff (the
        common OOXML boolean, OnOffValue) accepts both, so keep "1"/"0" there
        for compactness and stable round-trip with existing documents.
        """
        if schema_type in ("TrueFalseValue", "TrueFalseBlankValue"):
            return ('"true"', '"false"')
        return ('"1"', '"0"')

    def _emit_value_to_out(self, w: CppWriter, value_type: str, value_expr: str,
                           schema_type: str = "") -> None:
        """Append the XML-escaped textual form of ``value_expr`` to ``out``.

        ``value_type`` is the *unwrapped* attribute value type -- the
        optional/vector wrapper has already been peeled by the caller, so this
        handles only the leaf scalar/enum forms. Mirrors the per-type branches
        of GetAttribute() but writes straight into the buffer without
        retaining a formatted value and is XML-escaped (serialization output).

        ``schema_type`` is the original schema attribute type name (e.g.
        OnOffValue / TrueFalseValue) and disambiguates bool serialization.
        """
        integer_types = {
            "int", "int8_t", "int16_t", "int32_t", "int64_t",
            "uint8_t", "uint16_t", "uint32_t", "uint64_t",
        }
        if value_type == "std::string":
            w.writeln(f"openxml::internal::EscapeXmlTo(out, {value_expr});")
        elif value_type == "bool":
            _t, _f = self._bool_xml_literals(schema_type)
            w.writeln(f'openxml::internal::EscapeXmlTo(out, {value_expr} ? {_t} : {_f});')
        elif value_type in integer_types:
            w.writeln(f"openxml::internal::EscapeXmlTo(out, std::to_string({value_expr}));")
        elif value_type in ("float", "double"):
            w.writeln(f"openxml::internal::EscapeXmlTo(out, std::to_string({value_expr}));")
        elif value_type == "std::optional<bool>":
            # TrueFalseBlankValue (nested optional): value_expr is optional<bool>.
            # ST_TrueFalseBlank requires "true"/"false", not "1"/"0".
            w.writeln(f'openxml::internal::EscapeXmlTo(out, {value_expr}.value() ? "true" : "false");')
        else:
            # Enum type (e.g. openxml::wordprocessing::ThemeColorValues) ->
            # ns::ToString(value). Matches GetAttribute's enum conversion.
            type_parts = value_type.split("::")
            enum_ns = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
            to_string_func = f"{enum_ns}::ToString" if enum_ns else "ToString"
            w.writeln(f"openxml::internal::EscapeXmlTo(out, {to_string_func}({value_expr}));")

    def _write_attribute_serialize_impl(self, w: CppWriter, schema_type: SchemaType) -> None:
        """Write SerializeAttributesTo(std::string&) -- the typed-member direct
        serialization hot path.

        Mirrors GetAttributeNames()+GetAttribute() but writes straight into
        ``out``, eliminating the per-element ``vector<string>`` allocation, the
        string-name comparison chain, and formatted value storage. Only
        typed-engaged attributes are written, matching GetAttributeNames()
        semantics exactly. List (ListValue) attributes additionally honor a
        preserved raw value (E5) first, matching GetAttribute(); enum
        raw-preserved values are NOT written here -- they stay owned by
        WritePreservedAttributesTo() because their typed member is empty.
        """
        cls = schema_type.class_name
        w.writeln(f"void {cls}::SerializeAttributesTo(std::string& out) const {{")
        w.indent()

        for attr in schema_type.attributes:
            prop = sanitize_property_name(attr.property_name)
            member = self._to_member_name(prop)
            cpp_type = self.context.get_cpp_type(attr.type)
            if attr.qname.prefix:
                xml_name = f"{attr.qname.prefix}:{attr.qname.name}"
            else:
                xml_name = attr.qname.name

            if cpp_type.startswith("std::vector<"):
                # ListValue<T> -> std::vector<std::optional<X>>. Emit when
                # non-empty; raw-preserved value (E5) wins, else join engaged
                # optionals with single spaces (symmetric with LoadFromXmlNode).
                vector_inner = cpp_type[len("std::vector<"):-1]  # std::optional<X>
                if vector_inner.startswith("std::optional<") and vector_inner.endswith(">"):
                    unwrapped = vector_inner[len("std::optional<"):-1]  # X
                else:
                    unwrapped = vector_inner  # defensive: bare vector element
                w.writeln(f"if (!{member}.empty()) {{")
                w.indent()
                w.writeln(f'out += " {xml_name}=\\"";')
                w.writeln(f'if (auto _raw = FindExtendedAttribute("{xml_name}"); !_raw.empty()) {{')
                w.indent()
                w.writeln("openxml::internal::EscapeXmlTo(out, _raw);")
                w.dedent()
                w.writeln("} else {")
                w.indent()
                w.writeln("bool _first = true;")
                w.writeln(f"for (const auto& _e : {member}) {{")
                w.indent()
                w.writeln("if (_e.has_value()) {")
                w.indent()
                w.writeln("if (!_first) out += ' ';")
                w.writeln("_first = false;")
                self._emit_value_to_out(w, unwrapped, "_e.value()", attr.type)
                w.dedent()
                w.writeln("}")
                w.dedent()
                w.writeln("}")
                w.dedent()
                w.writeln("}")
                w.writeln("out += '\"';")
                w.dedent()
                w.writeln("}")
            elif cpp_type.startswith("std::optional<"):
                inner = cpp_type[len("std::optional<"):-1]  # X
                if cpp_type == "std::optional<std::optional<bool>>":
                    # TrueFalseBlankValue: need both outer and inner engagement.
                    w.writeln(f"if ({member}.has_value() && {member}.value().has_value()) {{")
                else:
                    w.writeln(f"if ({member}.has_value()) {{")
                w.indent()
                w.writeln(f'out += " {xml_name}=\\"";')
                self._emit_value_to_out(w, inner, f"{member}.value()", attr.type)
                w.writeln("out += '\"';")
                w.dedent()
                w.writeln("}")
            else:
                # Defensive: bare scalar (get_cpp_type normally wraps in
                # optional/vector). Always emit, matching GetAttributeNames'
                # defensive branch.
                w.writeln(f'out += " {xml_name}=\\"";')
                self._emit_value_to_out(w, cpp_type, member, attr.type)
                w.writeln("out += '\"';")

        w.dedent()
        w.writeln("}")

    def _emit_vector_token_to_string(self, w: CppWriter, inner_optional: str,
                                      value_expr: str) -> None:
        """Emit `temp += <convert(value_expr)>;` for one engaged list token.

        Args:
            inner_optional: the vector's inner type, always ``std::optional<X>``
                (e.g. ``std::optional<std::string>``, ``std::optional<int32_t>``,
                ``std::optional<ns::EnumType>``, ``std::optional<std::optional<bool>>``).
            value_expr: C++ expression yielding the engaged ``X`` (already dereferenced
                from the optional by the caller, e.g. ``member_[i].value()``).
        """
        integer_opts = {
            "std::optional<int>", "std::optional<int8_t>", "std::optional<int16_t>",
            "std::optional<int32_t>", "std::optional<int64_t>",
            "std::optional<uint8_t>", "std::optional<uint16_t>",
            "std::optional<uint32_t>", "std::optional<uint64_t>",
        }
        if inner_optional == "std::optional<std::string>":
            w.writeln(f"temp += {value_expr};")
        elif inner_optional == "std::optional<bool>":
            w.writeln(f'temp += ({value_expr} ? "1" : "0");')
        elif inner_optional == "std::optional<std::optional<bool>>":
            # TrueFalseBlank list: value_expr is std::optional<bool>; unwrap once more.
            w.writeln(f'temp += ({value_expr}.value() ? "1" : "0");')
        elif inner_optional in integer_opts or inner_optional in ("std::optional<float>",
                                                                   "std::optional<double>"):
            w.writeln(f"temp += std::to_string({value_expr});")
        elif inner_optional.startswith("std::optional<"):
            # Enum: std::optional<ns::EnumType> -> ns::ToString(value) overload.
            enum_type = inner_optional[len("std::optional<"):-1]
            type_parts = enum_type.split("::")
            enum_ns = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
            to_string_func = f"{enum_ns}::ToString" if enum_ns else "ToString"
            w.writeln(f"temp += {to_string_func}({value_expr});")
        else:
            # Unknown inner type - should not happen with the current type map.
            w.writeln(f"// TODO: convert list token of type {inner_optional} to string")

    def _emit_vector_token_from_string(self, w: CppWriter, inner_optional: str,
                                       member: str) -> None:
        """Emit code that converts the local ``tok`` (std::string) into one engaged
        optional pushed into ``member`` (a ``std::vector<std::optional<X>>``).

        Unrecognized tokens are skipped (``continue``) so a single bad value cannot
        corrupt the whole list or throw. Full raw retention for unknown enum tokens
        is layered in later via ``extendedAttributes_`` (E5 + B Step-1).
        """
        integer_opts = {
            "std::optional<int>": "int",
            "std::optional<int8_t>": "int8_t",
            "std::optional<int16_t>": "int16_t",
            "std::optional<int32_t>": "int32_t",
            "std::optional<int64_t>": "int64_t",
            "std::optional<uint8_t>": "uint8_t",
            "std::optional<uint16_t>": "uint16_t",
            "std::optional<uint32_t>": "uint32_t",
            "std::optional<uint64_t>": "uint64_t",
        }
        if inner_optional == "std::optional<std::string>":
            w.writeln(f"{member}.emplace_back(tok);")
        elif inner_optional == "std::optional<bool>":
            w.writeln('bool b = false;')
            w.writeln('if (tok == "1" || tok == "true" || tok == "on") b = true;')
            w.writeln('else if (tok == "0" || tok == "false" || tok == "off") b = false;')
            w.writeln('else { hasUnparsedToken = true; continue; }  // unrecognized bool token')
            w.writeln(f'{member}.emplace_back(b);')
        elif inner_optional == "std::optional<std::optional<bool>>":
            # TrueFalseBlank list
            w.writeln('std::optional<bool> b;')
            w.writeln('if (tok == "1" || tok == "true" || tok == "on") b = true;')
            w.writeln('else if (tok == "0" || tok == "false" || tok == "off") b = false;')
            w.writeln('else { hasUnparsedToken = true; continue; }  // unrecognized bool token')
            w.writeln(f'{member}.emplace_back(b);')
        elif inner_optional in integer_opts:
            numtype = integer_opts[inner_optional]
            w.writeln(f"{numtype} v;")
            w.writeln('auto [ptr, ec] = std::from_chars(tok.data(), tok.data() + tok.size(), v);')
            w.writeln('(void)ptr;')
            w.writeln('if (ec != std::errc{}) { hasUnparsedToken = true; continue; }  // unparseable numeric token')
            w.writeln(f'{member}.emplace_back(v);')
        elif inner_optional in ("std::optional<float>", "std::optional<double>"):
            numtype = inner_optional[len("std::optional<"):-1]
            w.writeln(f"{numtype} v;")
            w.writeln('auto [ptr, ec] = openxml::numeric::from_chars(tok.data(), tok.data() + tok.size(), v);')
            w.writeln('(void)ptr;')
            w.writeln('if (ec != std::errc{}) { hasUnparsedToken = true; continue; }  // unparseable numeric token')
            w.writeln(f'{member}.emplace_back(v);')
        elif inner_optional.startswith("std::optional<"):
            enum_type = inner_optional[len("std::optional<"):-1]
            type_parts = enum_type.split("::")
            enum_name = type_parts[-1] if type_parts else enum_type
            enum_ns = "::".join(type_parts[:-1]) if len(type_parts) > 1 else ""
            parse_func = f"{enum_ns}::Parse{enum_name}" if enum_ns else f"Parse{enum_name}"
            w.writeln(f'auto parsed = {parse_func}(tok);')
            w.writeln('if (parsed) {')
            w.indent()
            w.writeln(f'{member}.emplace_back(*parsed);')
            w.dedent()
            w.writeln('} else {')
            w.indent()
            # E5: unrecognized enum token -- flag for full-raw retention. The raw
            # value is stored after the token loop (see LoadFromXmlNode).
            w.writeln('hasUnparsedToken = true;')
            w.dedent()
            w.writeln('}')
        else:
            w.writeln(f'// TODO: parse list token of type {inner_optional}')
