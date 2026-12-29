"""
C++ Part class generator.

This module generates C++ header and source files for OpenXML Part types.
Parts are the files contained within an OpenXML package (ZIP archive).

Generated parts include:
- Content type and relationship type constants
- Root element accessor
- Child part accessors
- Version compatibility
"""

from typing import List, Tuple, Optional, Set
from pathlib import Path

from .schema_domains import domain
from .output import write_if_changed
from .models import Part, PartChild, OfficeVersion
from .loaders import GeneratorContext
from .cpp_writer import CppWriter


# Content types that require global numbering across the package.
# These parts are singleton per parent but need unique numbering across all instances.
# Based on .NET SDK's PartUriHelper._numberedContentTypes
NUMBERED_CONTENT_TYPES = frozenset(
    {
        # 11.3 WordprocessingML Parts
        "application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml",
        "application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml",
        # 12.3 SpreadsheetML Parts
        "application/vnd.openxmlformats-officedocument.spreadsheetml.chartsheet+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.dialogsheet+xml",
        "application/vnd.openxmlformats-officedocument.drawing+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.queryTable+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.revisionLog+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.tableSingleCells+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml",
        # 13.3 PresentationML Parts
        "application/vnd.openxmlformats-officedocument.presentationml.comments+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.handoutMaster+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.notesMaster+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.slide+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.slideUpdateInfo+xml",
        "application/vnd.openxmlformats-officedocument.presentationml.tags+xml",
        # 14.2 DrawingML Parts
        "application/vnd.openxmlformats-officedocument.drawingml.chart+xml",
        "application/vnd.openxmlformats-officedocument.drawingml.chartshapes+xml",
        "application/vnd.openxmlformats-officedocument.drawingml.diagramColors+xml",
        "application/vnd.openxmlformats-officedocument.drawingml.diagramData+xml",
        "application/vnd.openxmlformats-officedocument.drawingml.diagramLayout+xml",
        "application/vnd.openxmlformats-officedocument.drawingml.diagramStyle+xml",
        "application/vnd.openxmlformats-officedocument.theme+xml",
        "application/vnd.openxmlformats-officedocument.themeOverride+xml",
        # 15.2 Shared Parts
        "application/vnd.openxmlformats-officedocument.customXmlProperties+xml",
        "application/vnd.openxmlformats-officedocument.spreadsheetml.printerSettings",
        "application/vnd.openxmlformats-officedocument.wordprocessingml.printerSettings",
        "application/vnd.openxmlformats-officedocument.presentationml.printerSettings",
    }
)

# Path prefix overrides for specific (parent_part, child_part) relationships.
#
# Background: A child part's URI is constructed as:
#   {parent_dir}/{child_paths.general}/{numbered_name}
# where child_paths.general is the directory component from the part's JSON definition.
#
# When that formula produces the wrong URI (because the child lives in a different
# branch of the package hierarchy), add an override entry here.
#
# How to detect whether a new override is needed:
#   1. Open the C# SDK file:
#      generated/DocumentFormat.OpenXml/...Generator.OpenXmlGenerator/Part_<ParentPart>.g.cs
#   2. Find the Add<ChildPart>() method and read the Uri literal it passes to
#      OpenXmlPackage.InitPart() or AddNewPart<T>().
#   3. Compute what our formula would produce WITHOUT an override.
#   4. If the two URIs differ, add an entry mapping the relative path from the
#      parent's directory to the child's expected location.
#
# Example: ThemePart.paths.general = "theme".
#   SlideMasterPart lives at  ppt/slideMasters/slideMaster1.xml
#   Without override: formula gives  ppt/slideMasters/theme/theme1.xml  (WRONG)
#   C# SDK expects:                  ppt/theme/theme1.xml
#   Relative path from slideMasters/ to theme/ is  "../theme"  → add override.
_CHILD_PATH_OVERRIDES: dict[tuple[str, str], str] = {
    ("SlideMasterPart", "ThemePart"): "../theme",
}

# Relationship type URIs for DataPartReference children.
# Keys = "Name" field in Part JSON children with IsDataPartReference=true.
# URIs sourced from C# SDK DataPartReferenceRelationship subclasses.
_DATA_PART_REF_RELATIONSHIP_TYPES: dict[str, str] = {
    "AudioReferenceRelationship": "http://schemas.openxmlformats.org/officeDocument/2006/relationships/audio",
    "VideoReferenceRelationship": "http://schemas.openxmlformats.org/officeDocument/2006/relationships/video",
    "MediaReferenceRelationship": "http://schemas.microsoft.com/office/2007/relationships/media",
}

# Matrix-required Part classes that expose short <Root>() / <Children>() inline aliases
# and/or domain helper methods backed by manual detail headers.
_MATRIX_ROOT_ALIAS_PARTS = frozenset({
    "MainDocumentPart",
    "StyleDefinitionsPart",
    "StylesWithEffectsPart",
    "NumberingDefinitionsPart",
    "HeaderPart",
    "FooterPart",
    "WorkbookPart",
    "WorksheetPart",
    "SharedStringTablePart",
    "WorkbookStylesPart",
    "PresentationPart",
    "SlidePart",
    "SlideLayoutPart",
    "SlideMasterPart",
    "ThemePart",
    "ChartPart",
})

_MATRIX_PART_HELPER_INCLUDES: dict[str, str] = {
    "ThemePart": "openxml/drawing/DrawingHelpers.hpp",
    "ChartPart": "openxml/drawing/DrawingHelpers.hpp",
    "WorkbookPart": "openxml/spreadsheet/SpreadsheetHelpers.hpp",
    "SharedStringTablePart": "openxml/spreadsheet/SpreadsheetHelpers.hpp",
    "WorkbookStylesPart": "openxml/spreadsheet/SpreadsheetHelpers.hpp",
    "PresentationPart": "openxml/presentation/PresentationHelpers.hpp",
    "SlidePart": "openxml/presentation/PresentationHelpers.hpp",
}

_MATRIX_INFERRED_ROOT_TYPES: dict[str, tuple[str, str]] = {
    "StyleDefinitionsPart": ("w", "Styles"),
    "StylesWithEffectsPart": ("w", "Styles"),
}


def _office_version_to_cpp(version: "OfficeVersion") -> str:
    """Convert OfficeVersion enum to its C++ openxml::packaging::OfficeVersion equivalent."""
    _map = {
        OfficeVersion.Office2007:   "OfficeVersion::Office2007",
        OfficeVersion.Office2010:   "OfficeVersion::Office2010",
        OfficeVersion.Office2013:   "OfficeVersion::Office2013",
        OfficeVersion.Office2016:   "OfficeVersion::Office2016",
        OfficeVersion.Office2019:   "OfficeVersion::Office2019",
        OfficeVersion.Office2021:   "OfficeVersion::Office2021",
        OfficeVersion.Microsoft365: "OfficeVersion::Microsoft365",
    }
    return _map.get(version, "OfficeVersion::Office2007")


class PartGenerator:
    """
    Generator for C++ Part classes.

    Generates header (.hpp) and source (.cpp) files for each Part definition,
    with proper content types, relationships, and child part management.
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
        self.roots = []
        self.registrations = []

    def generate_all_parts(self) -> Tuple[List[str], List[str]]:
        """
        Generate all Part classes.

        Returns:
            Tuple of (header_files, source_files) generated
        """
        header_files = []
        source_files = []

        # Generate regular parts
        for name, part in self.context.loader.get_all_parts().items():
            header, source = self.generate_part(part)
            if header:
                header_files.append(header)
            if source:
                source_files.append(source)

        # Generate packages (WordprocessingDocument, SpreadsheetDocument, etc.)
        # All packages (Base == OpenXmlPackage) are fully hand-written in
        # include/openxml/packaging/ + src/packaging/, so we skip generating any
        # of them. Driving this from the data (is_package) rather than a hardcoded
        # name set means a future package .json is handled correctly instead of
        # emitting a stub-only class that collides with the manual one.
        for name, package in self.context.loader.get_all_packages().items():
            if package.is_package:
                # Skip generation - packages are fully manually implemented
                continue

            header, source = self.generate_package(package)
            if header:
                header_files.append(header)
            if source:
                source_files.append(source)

        return header_files, source_files

    def generate_part(self, part: Part) -> Tuple[Optional[str], Optional[str]]:
        """
        Generate header and source files for a Part.

        Args:
            part: Part definition

        Returns:
            Tuple of (header_path, source_path)
        """
        # Parts go in openxml/packaging namespace
        header_path = self.include_dir / "openxml" / "packaging" / f"{part.name}.hpp"
        source_path = self.src_dir / "openxml" / "packaging" / f"{part.name}.cpp"

        # Ensure directories exist
        header_path.parent.mkdir(parents=True, exist_ok=True)
        source_path.parent.mkdir(parents=True, exist_ok=True)

        # Generate header
        header_content = self._generate_part_header(part)
        write_if_changed(header_path, header_content)

        # Generate source
        source_content = self._generate_part_source(part)
        write_if_changed(source_path, source_content)

        return str(header_path), str(source_path)

    def generate_package(self, package: Part) -> Tuple[Optional[str], Optional[str]]:
        """
        Generate header and source files for a Package.

        Args:
            package: Package definition

        Returns:
            Tuple of (header_path, source_path)
        """
        header_path = self.include_dir / "openxml" / "packaging" / f"{package.name}.hpp"

        # Ensure directories exist
        header_path.parent.mkdir(parents=True, exist_ok=True)

        header_content = self._generate_package_header(package)
        write_if_changed(header_path, header_content)

        # Do NOT generate source file for packages - we implement them manually
        # source_path = self.src_dir / "openxml" / "packaging" / f"{package.name}.cpp"
        # source_content = self._generate_package_source(package)
        # with open(source_path, 'w', encoding='utf-8') as f:
        #     f.write(source_content)

        return str(header_path), None

    # =========================================================================
    # Part Header Generation
    # =========================================================================

    def _generate_part_header(self, part: Part) -> str:
        """Generate Part header file."""
        w = CppWriter()

        w.write_file_header()
        w.write_pragma_once()

        # Includes
        system_includes = [
            "memory",
            "optional",
            "string",
            "string_view",
            "vector",
            "expected",
        ]
        w.write_includes(system_includes, system=True)
        w.newline()

        # Base class and related includes
        includes = [
            "openxml/export.hpp",
            "openxml/packaging/OpenXmlPart.hpp",
        ]
        # Add root element include if specified
        if part.root_element:
            root_class = self._get_root_element_class(part)
            if root_class:
                root_include = self._get_root_element_include(part)
                if root_include:
                    includes.append(root_include)
        helper_inc = _MATRIX_PART_HELPER_INCLUDES.get(part.name)
        if helper_inc and helper_inc not in includes:
            includes.append(helper_inc)

        w.write_includes(includes, system=False)
        w.newline()

        # Forward declarations
        w.begin_namespace("openxml::packaging")
        w.newline()

        # Forward declare child part types
        child_parts = self._get_child_part_types(part)
        for child_type in sorted(child_parts):
            w.writeln(f"class {child_type};")
        if child_parts:
            w.newline()

        # Class documentation
        self._write_part_class_doc(w, part)

        # Class definition - use resolved base class
        base_class = self._get_resolved_base_class(part)
        w.begin_class(part.name, base_class, final=True,
                      export_macro="OPENXML_GENERATED_API")

        w.write_access_specifier("public")
        w.indent()

        # Type constants
        self._write_part_constants(w, part)
        w.newline()

        # Constructors
        self._write_part_constructors(w, part)
        w.newline()

        # Content type and relationship type accessors
        self._write_part_type_accessors(w, part)
        w.newline()

        # Root element accessor
        if part.root_element:
            self._write_root_element_accessor(w, part)
            w.newline()

        # Child part accessors
        if part.children:
            self._write_child_part_accessors(w, part)
            w.newline()

        # PartConstraints declaration
        non_data = [c for c in part.children if not c.is_data_part_reference]
        if non_data:
            self._write_part_constraints_declaration(w, part)
            w.newline()

        # DataPartReference methods
        data_refs = [c for c in part.children if c.is_data_part_reference
                     and c.name in _DATA_PART_REF_RELATIONSHIP_TYPES]
        if data_refs:
            self._write_data_part_ref_accessors(w, part, data_refs)
            w.newline()

        # Matrix domain helpers on specific Part classes
        self._write_matrix_part_helpers(w, part)

        # Version checking - TODO: uncomment when FileFormatVersions is defined
        # if part.version != OfficeVersion.Office2007:
        #     self._write_version_check(w, part)
        #     w.newline()

        # Private section
        w.dedent()
        w.write_access_specifier("private")
        w.indent()

        self._write_part_private_members(w, part)

        w.dedent()
        w.end_class()
        w.newline()

        w.end_namespace("openxml::packaging")

        return w.get_output()

    def _generate_part_source(self, part: Part) -> str:
        """Generate Part source file."""
        w = CppWriter()

        w.write_file_header()

        # Include own header
        w.write_include(f"openxml/packaging/{part.name}.hpp")

        # Include PartFactory for registration
        w.write_include("openxml/packaging/PartFactory.hpp")

        # Include OpenXmlPackage for Add/Get methods
        w.write_include("openxml/packaging/OpenXmlPackage.hpp")
        w.write_include("openxml/packaging/PartUri.hpp")

        # Include PartConstraintRule for constraint table implementations
        w.write_include("openxml/packaging/PartConstraintRule.hpp")

        w.newline()

        # Include child part headers
        child_parts = self._get_child_part_types(part)
        for child_type in sorted(child_parts):
            w.write_include(f"openxml/packaging/{child_type}.hpp")
        if child_parts:
            w.newline()

        w.begin_namespace("openxml::packaging")
        w.newline()

        # Constructor implementations
        self._write_part_constructor_impls(w, part)
        w.newline()

        # Type accessor implementations
        self._write_part_type_accessor_impls(w, part)
        w.newline()

        if part.root_element and (root := self._get_root_element_full_class(part)):
            owner = domain(root)
            path = self.src_dir / "roots" / owner / (part.name + ".cpp")
            path.parent.mkdir(parents=True, exist_ok=True)
            bridge = CppWriter()
            bridge.write_file_header()
            bridge.write_include(f"openxml/packaging/{part.name}.hpp")
            bridge.begin_namespace("openxml::packaging")
            self._write_root_element_impl(bridge, part)
            bridge.end_namespace("openxml::packaging")
            write_if_changed(path, bridge.get_output())
            self.roots.append((path, owner, part.name, root, part.content_type))

        # Child part implementations
        if part.children:
            self._write_child_part_impls(w, part)
            w.newline()

        # PartConstraints table implementation
        non_data = [c for c in part.children if not c.is_data_part_reference]
        if non_data:
            self._write_part_constraints_impl(w, part, non_data)
            w.newline()

        # DataPartReference method implementations
        data_refs = [c for c in part.children if c.is_data_part_reference
                     and c.name in _DATA_PART_REF_RELATIONSHIP_TYPES]
        if data_refs:
            self._write_data_part_ref_impls(w, part, data_refs)
            w.newline()

        # Version check implementation - TODO: uncomment when FileFormatVersions is defined
        # if part.version != OfficeVersion.Office2007:
        #     self._write_version_check_impl(w, part)

        w.end_namespace("openxml::packaging")

        if part.content_type:
            self.registrations.append(part.name)
            w.writeln("namespace openxml::packaging {")
            w.writeln(f"void Register{part.name}() {{")
            w.writeln(f"    PartFactory::Register({part.name}::kContentType, [] {{ return std::make_unique<{part.name}>(); }});")
            w.writeln("}")
            w.writeln("}")

        return w.get_output()

    # =========================================================================
    # Package Header Generation
    # =========================================================================

    def _generate_package_header(self, package: Part) -> str:
        """Generate Package header file."""
        w = CppWriter()

        w.write_file_header()
        w.write_pragma_once()

        system_includes = [
            "memory",
            "optional",
            "string",
            "string_view",
            "filesystem",
            "expected",
        ]
        w.write_includes(system_includes, system=True)
        w.newline()

        includes = [
            "openxml/export.hpp",
            "openxml/packaging/OpenXmlPackage.hpp",
        ]
        w.write_includes(includes, system=False)
        w.newline()

        w.begin_namespace("openxml::packaging")
        w.newline()

        # Forward declarations for main parts
        main_parts = self._get_main_part_types(package)
        for part_type in sorted(main_parts):
            w.writeln(f"class {part_type};")
        if main_parts:
            w.newline()

        # Class documentation
        w.write_doc_comment(
            f"Represents an OpenXML {package.name.replace('Document', ' document')}."
        )

        # Don't mark as final since OpenXmlPackage has pure virtual methods
        w.begin_class(package.name, "OpenXmlPackage", final=False,
                      export_macro="OPENXML_GENERATED_API")
        w.write_access_specifier("public")
        w.indent()

        # Static factory methods
        self._write_package_factory_methods(w, package)
        w.newline()

        # Main part accessor
        self._write_main_part_accessor(w, package)
        w.newline()

        # Add main document part method
        self._write_add_main_part_method(w, package)
        w.newline()

        # Save method (override from base)
        w.write_doc_comment(
            "Saves all parts and relationships to the package file.",
            returns="Success or error",
        )
        w.writeln(
            "[[nodiscard]] auto Save() -> std::expected<void, PackageError> override;"
        )
        w.newline()

        # Constructor (protected in base, package-private here)
        w.writeln(f"~{package.name}() override;")
        w.newline()

        w.dedent()
        w.write_access_specifier("protected")
        w.indent()

        # PrepareForSave hook for adding standard parts
        w.write_doc_comment("Prepare document for saving (add standard parts)")
        w.writeln("void PrepareForSave() override;")
        w.newline()

        w.dedent()
        w.write_access_specifier("private")
        w.indent()

        # Private constructor
        w.writeln(f"{package.name}();")
        w.newline()

        # Private helper methods
        self._write_private_package_helpers(w, package)

        w.dedent()
        w.end_class()
        w.newline()

        w.end_namespace("openxml::packaging")

        return w.get_output()

    def _generate_package_source(self, package: Part) -> str:
        """Generate Package source file."""
        w = CppWriter()

        w.write_file_header()

        w.write_include(f"openxml/packaging/{package.name}.hpp")
        w.newline()

        # Include main part headers
        main_parts = self._get_main_part_types(package)
        for part_type in sorted(main_parts):
            w.write_include(f"openxml/packaging/{part_type}.hpp")
        if main_parts:
            w.newline()

        w.begin_namespace("openxml::packaging")
        w.newline()

        # Constructor
        w.writeln(f"{package.name}::{package.name}() = default;")
        w.newline()

        # Destructor
        w.writeln(f"{package.name}::~{package.name}() = default;")
        w.newline()

        # Factory implementations
        self._write_package_factory_impls(w, package)
        w.newline()

        # Main part accessor implementation
        self._write_main_part_accessor_impl(w, package)

        w.end_namespace("openxml::packaging")

        return w.get_output()

    # =========================================================================
    # Helper Methods
    # =========================================================================

    def _get_child_part_types(self, part: Part) -> Set[str]:
        """Get unique child part type names."""
        return {
            child.name for child in part.children if not child.is_data_part_reference
        }

    def _find_part_definition(self, part_name: str) -> Optional[Part]:
        """Find a Part definition by name."""
        all_parts = self.context.loader.get_all_parts()
        all_packages = self.context.loader.get_all_packages()
        all_definitions = {**all_parts, **all_packages}
        return all_definitions.get(part_name)

    def _get_resolved_base_class(self, part: Part) -> str:
        """
        Get the resolved base class for a part.

        If the specified base class exists as a generated part, use it.
        Otherwise fall back to OpenXmlPart.
        """
        if part.base == "OpenXmlPart" or part.base == "OpenXmlPackage":
            return part.base

        # Check if the base class is a known part
        all_parts = self.context.loader.get_all_parts()
        if part.base in all_parts:
            return part.base

        # Fall back to OpenXmlPart
        return "OpenXmlPart"

    def _get_main_part_types(self, package: Part) -> Set[str]:
        """Get main part types for a package."""
        # Usually just the main document part
        result = set()
        for child in package.children:
            if "Main" in child.name or "Document" in child.name:
                result.add(child.name)
        return result

    def _get_root_element_info(self, part: Part) -> Optional[tuple]:
        """
        Get root element info for a part.

        Returns:
            Tuple of (class_name, full_cpp_namespace, include_path) or None if not found
        """
        if not part.root_element:
            return None

        if not part.root:
            inferred = _MATRIX_INFERRED_ROOT_TYPES.get(part.name)
            if not inferred:
                return None
            prefix, derived_class = inferred
            root_type = self.context.loader.get_type_by_class(prefix, derived_class)
            if not root_type or not root_type.class_name:
                return None
            actual_prefix = root_type.name.qname.prefix
            cpp_ns = self.context.loader.get_cpp_namespace(actual_prefix) or "openxml"
            return (root_type.class_name, cpp_ns, f"{cpp_ns.replace('::', '/')}/{root_type.class_name}.hpp")

        prefix = part.root.prefix

        # Try multiple lookup methods to find the type
        root_type = None
        class_name = None

        # Track the actual element namespace prefix (may differ from root type prefix)
        actual_prefix = prefix

        # Method 1: Try looking up by type name from root QName (most specific)
        # This is the most reliable method because CT_ type names are unique per namespace.
        # It avoids ambiguity when multiple elements share the same local name (e.g., p:sld
        # is shared by Slide, OutlineViewSlideListEntry, and SlideListEntry in the presentation
        # namespace). By using the schema type name (CT_Slide → Slide), we always get the right class.
        type_name = part.root.name  # e.g., "CT_Slide", "CT_CalcChain"
        if type_name.startswith("CT_"):
            derived_class = type_name[3:]  # Remove "CT_" prefix → "Slide"
            root_type = self.context.loader.get_type_by_class(prefix, derived_class)
            if root_type and root_type.class_name:
                elem_prefix = root_type.name.qname.prefix
                # If element namespace doesn't match the Part's root namespace prefix, a naming
                # convention mismatch may have picked up an extension schema element (e.g.,
                # x:CT_pivotTableDefinition type → xr:pivotTableDefinition extension element vs
                # x:pivotTableDefinition base element). Try the capitalized variant which is more
                # likely to match the base class in the expected namespace.
                if elem_prefix != prefix:
                    cap_class = derived_class[0].upper() + derived_class[1:] if derived_class else ""
                    if cap_class and cap_class != derived_class:
                        better = self.context.loader.get_type_by_class(prefix, cap_class)
                        if better and better.class_name and better.name.qname.prefix == prefix:
                            root_type = better
                class_name = root_type.class_name
                actual_prefix = root_type.name.qname.prefix

        # Method 2: Try looking up by class name (capitalized root element)
        if not class_name:
            capitalized = part.root_element[0].upper() + part.root_element[1:]
            root_type = self.context.loader.get_type_by_class(prefix, capitalized)
            if root_type and root_type.class_name:
                class_name = root_type.class_name
                # Extract actual element prefix from the type's qname
                actual_prefix = root_type.name.qname.prefix

        # Method 3: Try looking up by typed element's qname
        # NOTE: This can be ambiguous when multiple elements have the same local name.
        # Use this only as a fallback after type-name-based methods fail.
        if not class_name:
            typed_elem = self.context.loader.get_typed_element_by_qname(
                prefix, part.root_element
            )
            if typed_elem:
                class_name = typed_elem.class_name
                actual_prefix = typed_elem.name.qname.prefix

        # Method 4: Search ALL namespaces for an element with matching local name
        # This is a fallback for cases where the root element is in a different namespace
        # than indicated by the Root type (e.g., ChartDrawingPart has cdr:CT_Drawing but c:userShapes)
        if not class_name:
            for ns_uri, typed_ns in self.context.loader._typed.items():
                for elem in typed_ns.elements:
                    if elem.name.qname.name == part.root_element:
                        class_name = elem.class_name
                        actual_prefix = elem.name.qname.prefix
                        break
                if class_name:
                    break

        if not class_name:
            # Type doesn't exist in schema - skip generating root element accessors
            return None

        # Get the C++ namespace for this type
        # IMPORTANT: Use the actual element's prefix for namespace lookup (may differ from root type prefix)
        cpp_ns = self.context.loader.get_cpp_namespace(actual_prefix)
        if not cpp_ns:
            cpp_ns = "openxml"

        return (class_name, cpp_ns, f"{cpp_ns.replace('::', '/')}/{class_name}.hpp")

    def _get_root_element_class(self, part: Part) -> Optional[str]:
        """Get the root element class name for a part (without namespace)."""
        info = self._get_root_element_info(part)
        return info[0] if info else None

    def _get_root_element_full_class(self, part: Part) -> Optional[str]:
        """Get the fully qualified root element class name (with namespace)."""
        info = self._get_root_element_info(part)
        if info:
            return f"{info[1]}::{info[0]}"
        return None

    def _get_root_element_include(self, part: Part) -> Optional[str]:
        """Get include path for root element."""
        info = self._get_root_element_info(part)
        return info[2] if info else None

    def _write_part_class_doc(self, w: CppWriter, part: Part) -> None:
        """Write Part class documentation."""
        summary = f"Defines the {part.name} class."
        if part.target:
            summary += f"\n\nDefault path: {part.paths.general}/{part.target}"
        if part.version != OfficeVersion.Office2007:
            summary += f"\n\nAvailable in {part.version.value} and later."
        w.write_doc_comment(summary)

    def _write_part_constants(self, w: CppWriter, part: Part) -> None:
        """Write Part constants."""
        if part.content_type:
            w.write_brief_comment("Content type for this part")
            w.write_static_constexpr(
                "kContentType", "std::string_view", f'"{part.content_type}"'
            )

        w.write_brief_comment("Relationship type for this part")
        w.write_static_constexpr(
            "kRelationshipType", "std::string_view", f'"{part.relationship_type}"'
        )

        if part.target:
            w.write_brief_comment("Default target name")
            w.write_static_constexpr(
                "kDefaultTarget", "std::string_view", f'"{part.target}"'
            )

    def _write_part_constructors(self, w: CppWriter, part: Part) -> None:
        """Write Part constructors."""
        w.write_doc_comment(f"Creates a new {part.name} instance.")
        w.writeln(f"{part.name}();")
        w.newline()

        w.writeln(f"~{part.name}() override;")
        w.newline()

        # Delete copy and move (base class has unique_ptr, making move implicitly deleted)
        w.writeln(f"{part.name}(const {part.name}&) = delete;")
        w.writeln(f"{part.name}& operator=(const {part.name}&) = delete;")
        w.writeln(f"{part.name}({part.name}&&) = delete;")
        w.writeln(f"{part.name}& operator=({part.name}&&) = delete;")

    def _write_part_type_accessors(self, w: CppWriter, part: Part) -> None:
        """Write content type and relationship type accessors."""
        w.write_doc_comment("Gets the content type.", returns="Content type string")
        w.writeln(
            "[[nodiscard]] auto GetContentType() const -> std::string_view override;"
        )
        w.newline()

        w.write_doc_comment(
            "Gets the relationship type.", returns="Relationship type URI"
        )
        w.writeln(
            "[[nodiscard]] auto GetRelationshipType() const -> std::string_view override;"
        )

    def _write_root_element_accessor(self, w: CppWriter, part: Part) -> None:
        """Write root element accessor."""
        root_class = self._get_root_element_class(part)
        full_class = self._get_root_element_full_class(part)
        if not root_class or not full_class:
            return

        w.writeln("// ===== Root Element =====")
        w.newline()

        w.write_doc_comment(
            f"Gets the {root_class} root element.",
            returns=f"Pointer to {root_class} or nullptr",
        )
        w.writeln(f"[[nodiscard]] auto Get{root_class}() -> {full_class}*;")
        w.newline()

        w.writeln(f"[[nodiscard]] auto Get{root_class}() const -> const {full_class}*;")
        w.newline()

        w.write_doc_comment(
            f"Sets the {root_class} root element.",
            params={"element": "The root element"},
        )
        w.writeln(f"void Set{root_class}(std::unique_ptr<{full_class}> element);")

        if part.name in _MATRIX_ROOT_ALIAS_PARTS:
            w.newline()
            w.writeln(f"[[nodiscard]] auto {root_class}() -> {full_class}* {{ return Get{root_class}(); }}")
            w.writeln(f"[[nodiscard]] auto {root_class}() const -> const {full_class}* {{ return Get{root_class}(); }}")

    def _write_child_part_accessors(self, w: CppWriter, part: Part) -> None:
        """Write child part accessors."""
        w.writeln("// ===== Child Parts =====")
        w.newline()

        for child in part.children:
            if child.is_data_part_reference:
                continue

            api_name = child.api_name
            child_type = child.name
            qual_child_type = f"openxml::packaging::{child_type}"
            child_part_def = self._find_part_definition(child_type)
            # Parts without a fixed content type (ImagePart, EmbeddedObjectPart,
            # CustomXmlPart, ...) cannot synthesize a URI/content-type on their own;
            # the caller must supply both. This mirrors C# AddNewPart<T>(id, ct, ext)
            # and avoids emitting imageN.xml with an empty/wrong content type.
            is_variable_content = (
                child_part_def is not None and not child_part_def.content_type
            )

            if child.max_occurs_greater_than_one:
                # Multiple parts - return collection
                w.write_doc_comment(
                    f"Gets all {api_name}.", returns=f"Collection of {child_type}"
                )
                w.writeln(
                    f"[[nodiscard]] auto Get{api_name}() -> std::vector<{qual_child_type}*>;"
                )
                if part.name in _MATRIX_ROOT_ALIAS_PARTS:
                    w.writeln(
                        f"[[nodiscard]] auto {api_name}() -> std::vector<{qual_child_type}*> {{ return Get{api_name}(); }}"
                    )
                w.newline()

                if is_variable_content:
                    w.write_doc_comment(
                        f"Adds a new {child_type} with an explicit content type and file "
                        f"extension (e.g. \"image/png\", \"png\"). Required because "
                        f"{child_type} has no fixed content type.",
                        params={
                            "contentType": "MIME content type (e.g. \"image/png\")",
                            "extension": "File extension with or without leading dot (e.g. \"png\" or \".png\")",
                        },
                        returns=f"Pointer to the added part",
                    )
                    w.writeln(
                        f"auto Add{child_type}(std::string_view contentType, "
                        f"std::string_view extension) -> {qual_child_type}*;"
                    )
                else:
                    w.write_doc_comment(
                        f"Adds a new {child_type}.", returns=f"Pointer to the added part"
                    )
                    w.writeln(f"auto Add{child_type}() -> {qual_child_type}*;")
            else:
                # Single part
                w.write_doc_comment(
                    f"Gets the {api_name}.",
                    returns=f"Pointer to {child_type} or nullptr",
                )
                w.writeln(f"[[nodiscard]] auto Get{api_name}() -> {qual_child_type}*;")
                w.newline()

                w.writeln(
                    f"[[nodiscard]] auto Get{api_name}() const -> const {qual_child_type}*;"
                )
                if part.name in _MATRIX_ROOT_ALIAS_PARTS:
                    w.writeln(f"[[nodiscard]] auto {api_name}() -> {qual_child_type}* {{ return Get{api_name}(); }}")
                    w.writeln(f"[[nodiscard]] auto {api_name}() const -> const {qual_child_type}* {{ return Get{api_name}(); }}")
                w.newline()

                # C# SDK alignment: Add method for singleton parts
                if is_variable_content:
                    w.write_doc_comment(
                        f"Adds a new {api_name} with an explicit content type and file "
                        f"extension. Required because {child_type} has no fixed content type.",
                        params={
                            "contentType": "MIME content type (e.g. \"image/png\")",
                            "extension": "File extension with or without leading dot (e.g. \"png\" or \".png\")",
                        },
                        returns=f"Pointer to the added or existing part",
                    )
                    w.writeln(
                        f"auto Add{api_name}(std::string_view contentType, "
                        f"std::string_view extension) -> {qual_child_type}*;"
                    )
                else:
                    w.write_doc_comment(
                        f"Adds a new {api_name} (C# SDK aligned).",
                        returns=f"Pointer to the added or existing part",
                    )
                    w.writeln(f"auto Add{api_name}() -> {qual_child_type}*;")

            w.newline()

    def _write_matrix_part_helpers(self, w: CppWriter, part: Part) -> None:
        """Write Matrix-aligned inline helper methods on specific Part classes."""
        if part.name == "ThemePart":
            w.writeln("[[nodiscard]] auto TryGetTheme() -> std::expected<openxml::drawing::Theme*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::drawing::detail::TryGetThemeRoot(*this);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto TryGetTheme() const -> std::expected<const openxml::drawing::Theme*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::drawing::detail::TryGetThemeRoot(*this);")
            w.writeln("}")
            w.newline()
        elif part.name == "ChartPart":
            w.writeln("[[nodiscard]] auto TryGetChartSpace() -> std::expected<openxml::drawing::charts::ChartSpace*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::drawing::detail::TryGetChartSpaceRoot(*this);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto TryGetChartSpace() const -> std::expected<const openxml::drawing::charts::ChartSpace*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::drawing::detail::TryGetChartSpaceRoot(*this);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetEmbeddedWorkbook() -> std::expected<openxml::drawing::charts::EmbeddedWorkbookInfo, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::drawing::detail::GetChartEmbeddedWorkbook(*this);")
            w.writeln("}")
            w.newline()
        elif part.name == "WorkbookPart":
            w.writeln("[[nodiscard]] auto InsertSheet(std::string_view name, std::optional<std::size_t> position = std::nullopt) -> std::expected<openxml::packaging::WorksheetPart*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::spreadsheet::detail::InsertWorkbookSheet(*this, name, position);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetWorksheetPartBySheetName(std::string_view name) -> openxml::packaging::WorksheetPart* {")
            w.writeln("    return openxml::spreadsheet::detail::GetWorksheetPartBySheetName(*this, name);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto DeleteSheet(std::string_view name) -> std::expected<void, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::spreadsheet::detail::DeleteWorkbookSheet(*this, name);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetOrAddSharedStringTablePart() -> openxml::packaging::SharedStringTablePart* {")
            w.writeln("    return openxml::spreadsheet::detail::GetOrAddSharedStringTablePart(*this);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetOrAddWorkbookStylesPart() -> openxml::packaging::WorkbookStylesPart* {")
            w.writeln("    return openxml::spreadsheet::detail::GetOrAddWorkbookStylesPart(*this);")
            w.writeln("}")
            w.newline()
        elif part.name == "SharedStringTablePart":
            w.writeln("[[nodiscard]] auto GetItem(std::uint32_t index) -> openxml::spreadsheet::SharedStringItem* {")
            w.writeln("    return openxml::spreadsheet::detail::GetSharedStringTablePartItem(*this, index);")
            w.writeln("}")
            w.writeln("auto AppendOrFind(std::string_view text) -> std::uint32_t {")
            w.writeln("    return openxml::spreadsheet::detail::AppendOrFindSharedStringTablePart(*this, text);")
            w.writeln("}")
            w.newline()
        elif part.name == "WorkbookStylesPart":
            w.writeln("auto EnsureMinimalStylesheet() -> openxml::spreadsheet::Stylesheet* {")
            w.writeln("    return openxml::spreadsheet::detail::EnsureMinimalStylesheet(*this);")
            w.writeln("}")
            w.newline()
        elif part.name == "PresentationPart":
            w.writeln("[[nodiscard]] auto AddNewSlidePart(std::optional<std::size_t> position = std::nullopt) -> std::expected<openxml::packaging::SlidePart*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::presentation::detail::AddNewSlidePart(*this, position);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetSlidePartById(std::string_view rId) -> std::expected<openxml::packaging::SlidePart*, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::presentation::detail::GetSlidePartById(*this, rId);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto GetSlidePartsInOrder() -> std::vector<openxml::packaging::SlidePart*> {")
            w.writeln("    return openxml::presentation::detail::GetSlidePartsInOrder(*this);")
            w.writeln("}")
            w.writeln("[[nodiscard]] auto DeleteSlide(std::size_t index) -> std::expected<void, openxml::diagnostics::ErrorInfo> {")
            w.writeln("    return openxml::presentation::detail::DeleteSlideFromPresentation(*this, index);")
            w.writeln("}")
            w.newline()
        elif part.name == "SlidePart":
            w.writeln("[[nodiscard]] auto AddImagePartWithId(std::string_view contentType, std::string_view extension) -> std::pair<openxml::packaging::ImagePart*, std::string> {")
            w.writeln("    return openxml::presentation::detail::AddSlideImagePart(*this, contentType, extension);")
            w.writeln("}")
            w.newline()

    def _write_version_check(self, w: CppWriter, part: Part) -> None:
        """Write version compatibility check."""
        w.write_doc_comment(
            "Checks if the part is available in the given version.",
            params={"version": "File format version to check"},
            returns="True if available",
        )
        w.writeln(
            "[[nodiscard]] auto IsInVersion(FileFormatVersions version) const -> bool;"
        )

    def _write_part_private_members(self, w: CppWriter, part: Part) -> None:
        """Write private members."""
        # Note: root element is now stored in base class OpenXmlPart::impl_->rootElement
        # No need to declare a separate member in derived classes
        pass

    # =========================================================================
    # Source Implementations
    # =========================================================================

    def _write_part_constructor_impls(self, w: CppWriter, part: Part) -> None:
        """Write Part constructor implementations."""
        w.writeln(f"{part.name}::{part.name}() = default;")
        w.newline()
        w.writeln(f"{part.name}::~{part.name}() = default;")

    def _write_part_type_accessor_impls(self, w: CppWriter, part: Part) -> None:
        """Write type accessor implementations."""
        content_type = part.content_type or ""

        w.writeln(f"auto {part.name}::GetContentType() const -> std::string_view {{")
        if part.has_fixed_content:
            w.writeln("    return kContentType;")
        else:
            w.writeln(
                "    return OpenXmlPart::GetContentType();  // Use dynamically set content type"
            )
        w.writeln("}")
        w.newline()

        w.writeln(
            f"auto {part.name}::GetRelationshipType() const -> std::string_view {{"
        )
        w.writeln("    return kRelationshipType;")
        w.writeln("}")

    def _write_root_element_impl(self, w: CppWriter, part: Part) -> None:
        """Write root element accessor implementations."""
        root_class = self._get_root_element_class(part)
        full_class = self._get_root_element_full_class(part)
        if not root_class or not full_class:
            return

        # Non-const getter - delegates to base class and performs dynamic_cast
        w.writeln(f"auto {part.name}::Get{root_class}() -> {full_class}* {{")
        w.writeln("    auto* root = GetRootElement();")
        w.writeln("    if (!root) {")
        w.writeln("        // Auto-load on first access")
        w.writeln("        std::ignore = Load();")
        w.writeln("        root = GetRootElement();")
        w.writeln("    }")
        w.writeln(f"    return dynamic_cast<{full_class}*>(root);")
        w.writeln("}")
        w.newline()

        # Const getter - delegates to base class and performs dynamic_cast
        w.writeln(
            f"auto {part.name}::Get{root_class}() const -> const {full_class}* {{"
        )
        w.writeln("    const auto* root = GetRootElement();")
        w.writeln(f"    return dynamic_cast<const {full_class}*>(root);")
        w.writeln("}")
        w.newline()

        # Setter - delegates to base class SetRootElement
        w.writeln(
            f"void {part.name}::Set{root_class}(std::unique_ptr<{full_class}> element) {{"
        )
        w.writeln("    SetRootElement(std::move(element));")
        w.writeln("}")

    def _write_child_part_impls(self, w: CppWriter, part: Part) -> None:
        """Write child part accessor implementations."""
        for child in part.children:
            if child.is_data_part_reference:
                continue

            api_name = child.api_name
            child_type = child.name
            qual_child_type = f"openxml::packaging::{child_type}"
            child_part_def = self._find_part_definition(child_type)
            # Parts without a fixed content type need the caller to supply
            # contentType + extension (see _write_child_part_accessors).
            is_variable_content = (
                child_part_def is not None and not child_part_def.content_type
            )
            # Path prefix for the child's URI (e.g. "../media/" for images).
            path_prefix = ""
            _override = _CHILD_PATH_OVERRIDES.get((part.name, child_type))
            if _override is not None:
                path_prefix = _override + "/"
            elif child_part_def and child_part_def.paths.general != ".":
                path_prefix = child_part_def.paths.general + "/"

            if child.max_occurs_greater_than_one:
                # Getter for multi-instance parts
                w.writeln(
                    f"auto {part.name}::Get{api_name}() -> std::vector<{qual_child_type}*> {{"
                )
                w.indent()
                w.writeln(f"std::vector<{qual_child_type}*> result;")
                w.writeln(f"for (auto* part : GetParts()) {{")
                w.indent()
                w.writeln(f"if (auto* typed = dynamic_cast<{qual_child_type}*>(part)) {{")
                w.indent()
                w.writeln(f"result.push_back(typed);")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")
                w.writeln(f"return result;")
                w.dedent()
                w.writeln("}")
                w.newline()

                # Add method for multi-instance parts
                if is_variable_content:
                    w.writeln(
                        f"auto {part.name}::Add{child_type}(std::string_view contentType, "
                        f"std::string_view extension) -> {qual_child_type}* {{"
                    )
                else:
                    w.writeln(f"auto {part.name}::Add{child_type}() -> {qual_child_type}* {{")
                w.indent()

                if is_variable_content:
                    # Normalize the caller-supplied extension: accept "png" or ".png".
                    w.writeln(f"// 0. Normalize file extension (strip optional leading dot)")
                    w.writeln(f'std::string ext{{extension}};')
                    w.writeln(f'if (!ext.empty() && ext.front() == \'.\') ext.erase(ext.begin());')

                # Similar to singleton, but no check for existing
                w.writeln(f"// 1. Create new part instance")
                w.writeln(f"auto part = std::make_unique<{qual_child_type}>();")
                w.newline()

                w.writeln(f"// 2. Construct URI relative to parent part's location")
                w.writeln(f"std::string parentUri = std::string(GetUri());")
                w.writeln(
                    f"std::string parentDir = parentUri.substr(0, parentUri.rfind('/') + 1);"
                )
                w.writeln(
                    f"// For multi-instance parts, count globally across the package (C# SDK behavior)"
                )
                w.writeln(f"int instanceNum = 1;")
                w.writeln(f"auto* pkg = GetInternalPackage();")
                w.writeln(f"if (pkg) {{")
                w.indent()
                w.writeln(f"for (auto* p : pkg->GetParts()) {{")
                w.indent()
                w.writeln(f"if (dynamic_cast<{qual_child_type}*>(p)) {{")
                w.indent()
                w.writeln(f"++instanceNum;")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")

                # Use NormalizePath to resolve ".." and "." in the path.
                # Variable-content parts use the caller extension; fixed-content
                # parts keep ".xml".
                if is_variable_content:
                    w.writeln(
                        f'std::string uri = OpenXmlPart::NormalizePath(parentDir + "{path_prefix}" '
                        f'+ std::string({qual_child_type}::kDefaultTarget) + std::to_string(instanceNum) + "." + ext);'
                    )
                else:
                    w.writeln(
                        f'std::string uri = OpenXmlPart::NormalizePath(parentDir + "{path_prefix}" + std::string({qual_child_type}::kDefaultTarget) + std::to_string(instanceNum) + ".xml");'
                    )
                w.newline()

                w.writeln(f"// 3. Configure part with URI")
                w.writeln("auto* uriOwner = GetInternalPackage();")
                w.writeln("if (!uriOwner) return nullptr;")
                w.writeln("auto uniqueUri = uriOwner->GetUniquePartUri(uri);")
                w.writeln("if (!uniqueUri) return nullptr;")
                w.writeln("uri = std::move(*uniqueUri);")
                w.writeln("auto relativeTarget = MakeRelativePartUri(parentUri, uri);")
                w.writeln("if (!relativeTarget) return nullptr;")
                w.writeln(f"std::ignore = part->SetUri(uri);")
                if is_variable_content:
                    w.writeln(f'std::ignore = part->SetContentType(std::string(contentType));')
                elif child_part_def and child_part_def.content_type:
                    w.writeln(
                        f"std::ignore = part->SetContentType(std::string({qual_child_type}::kContentType));"
                    )
                w.newline()

                w.writeln(f"// 4. Get package and register content type")
                w.writeln(f"auto* package = GetInternalPackage();")
                w.writeln(f"if (!package) {{ return nullptr; }}")
                if is_variable_content:
                    # Register as <Default Extension="ext" ContentType="..."/> (not an Override).
                    w.writeln(f'if (!ext.empty() && !package->HasDefaultExtension(ext)) {{')
                    w.indent()
                    w.writeln(f'std::ignore = package->RegisterContentType(ext, std::string(contentType));')
                    w.dedent()
                    w.writeln(f"}}")
                elif child_part_def and child_part_def.content_type:
                    w.writeln(
                        f"std::ignore = package->SetPartContentType(uri, std::string({qual_child_type}::kContentType));"
                    )
                w.newline()

                w.writeln(f"// 5. Store raw pointer before transferring ownership")
                w.writeln(f"auto* ptr = part.get();")
                w.newline()

                w.writeln(f"// 6. Add to package (transfers ownership)")
                w.writeln(f"package->AddPart(std::move(part));")
                w.newline()

                w.writeln(f"// 7. Create relationship from this part to child part")
                w.writeln(f"std::string rId = GenerateNextRelationshipId();")
                w.writeln(
                    f"CreateRelationship(rId, std::string({qual_child_type}::kRelationshipType), *relativeTarget);"
                )
                w.newline()

                # 8. Register in cache
                w.writeln(f"// 8. Register in cache")
                w.writeln(f"RegisterChildPart(rId, ptr);")
                w.newline()

                w.writeln(f"return ptr;")
                w.dedent()
                w.writeln("}")
            else:
                # Non-const getter for singleton parts with lazy loading fallback
                w.writeln(f"auto {part.name}::Get{api_name}() -> {qual_child_type}* {{")
                w.indent()
                w.writeln(f"// Search through cached parts first")
                w.writeln(f"for (auto* part : GetParts()) {{")
                w.indent()
                w.writeln(f"if (auto* typed = dynamic_cast<{qual_child_type}*>(part)) {{")
                w.indent()
                w.writeln(f"return typed;")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")
                w.newline()
                w.writeln(f"// Lazy loading fallback: search relationships")
                w.writeln(
                    f"auto rels = GetRelationshipsByType({qual_child_type}::kRelationshipType);"
                )
                w.writeln(f"if (!rels.empty()) {{")
                w.indent()
                w.writeln(f"// Found relationship - load the part on demand")
                w.writeln(f"std::string targetUri(rels[0].second);")
                w.writeln(f"if (!targetUri.empty() && targetUri[0] != '/') {{")
                w.indent()
                w.writeln(f'targetUri = "/" + targetUri;')
                w.dedent()
                w.writeln(f"}}")
                w.writeln(f"auto* package = GetInternalPackage();")
                w.writeln(f"if (package) {{")
                w.indent()
                w.writeln(f"if (auto* existingPart = package->GetPart(targetUri)) {{")
                w.indent()
                w.writeln(f"RegisterChildPart(rels[0].first, existingPart);")
                w.writeln(f"return dynamic_cast<{qual_child_type}*>(existingPart);")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")
                w.dedent()
                w.writeln(f"}}")
                w.writeln(f"return nullptr;")
                w.dedent()
                w.writeln("}")
                w.newline()

                # Const getter for singleton parts
                w.writeln(
                    f"auto {part.name}::Get{api_name}() const -> const {qual_child_type}* {{"
                )
                w.indent()
                w.writeln(f"// Const version delegates to non-const via const_cast")
                w.writeln(
                    f"return const_cast<const {qual_child_type}*>(const_cast<{part.name}*>(this)->Get{api_name}());"
                )
                w.dedent()
                w.writeln("}")
                w.newline()

                # C# SDK alignment: Add method implementation for singleton parts
                if is_variable_content:
                    w.writeln(
                        f"auto {part.name}::Add{api_name}(std::string_view contentType, "
                        f"std::string_view extension) -> {qual_child_type}* {{"
                    )
                else:
                    w.writeln(f"auto {part.name}::Add{api_name}() -> {qual_child_type}* {{")
                w.indent()

                if is_variable_content:
                    w.writeln(f"// 0. Normalize file extension (strip optional leading dot)")
                    w.writeln(f'std::string ext{{extension}};')
                    w.writeln(f'if (!ext.empty() && ext.front() == \'.\') ext.erase(ext.begin());')
                    w.newline()

                # 1. Check if already exists
                w.writeln(f"// 1. Check if part already exists (idempotent)")
                w.writeln(f"auto* existing = Get{api_name}();")
                w.writeln(f"if (existing) {{ return existing; }}")
                w.newline()

                # 2. Create new part
                w.writeln(f"// 2. Create new part instance")
                w.writeln(f"auto part = std::make_unique<{qual_child_type}>();")
                w.newline()

                # Check if this singleton part needs global numbering
                # Based on .NET SDK's PartUriHelper._numberedContentTypes
                # These parts are singleton per parent but need unique numbering across the package
                needs_global_numbering = (
                    child_part_def is not None
                    and child_part_def.content_type is not None
                    and child_part_def.content_type in NUMBERED_CONTENT_TYPES
                )

                # 3. Construct URI based on parent's location
                w.writeln(f"// 3. Construct URI relative to parent part's location")
                w.writeln(f"std::string parentUri = std::string(GetUri());")
                w.writeln(
                    f"std::string parentDir = parentUri.substr(0, parentUri.rfind('/') + 1);"
                )

                if is_variable_content:
                    # Variable-content singleton: extension from caller, no global numbering.
                    w.writeln(
                        f'std::string uri = OpenXmlPart::NormalizePath(parentDir + "{path_prefix}" '
                        f'+ std::string({qual_child_type}::kDefaultTarget) + "." + ext);'
                    )
                elif needs_global_numbering:
                    # Get global part count for unique numbering
                    w.writeln(f"// Get global {child_type} count for unique numbering")
                    w.writeln(f"int instanceNum = 1;")
                    w.writeln(f"auto* package = GetInternalPackage();")
                    w.writeln(f"if (package) {{")
                    w.indent()
                    w.writeln(f"auto allParts = package->GetParts();")
                    w.writeln(f"for (auto* p : allParts) {{")
                    w.indent()
                    w.writeln(f"if (dynamic_cast<{qual_child_type}*>(p)) {{")
                    w.indent()
                    w.writeln(f"instanceNum++;")
                    w.dedent()
                    w.writeln(f"}}")
                    w.dedent()
                    w.writeln(f"}}")
                    w.dedent()
                    w.writeln(f"}}")
                    w.newline()
                    w.writeln(
                        f'std::string uri = OpenXmlPart::NormalizePath(parentDir + "{path_prefix}" + std::string({qual_child_type}::kDefaultTarget) + std::to_string(instanceNum) + ".xml");'
                    )
                else:
                    # Use NormalizePath to resolve ".." and "." in the path
                    w.writeln(
                        f'std::string uri = OpenXmlPart::NormalizePath(parentDir + "{path_prefix}" + std::string({qual_child_type}::kDefaultTarget) + ".xml");'
                    )
                w.newline()

                # 4. Set URI and ContentType
                w.writeln(f"// 4. Configure part with URI")
                w.writeln("auto* uriOwner = GetInternalPackage();")
                w.writeln("if (!uriOwner) return nullptr;")
                w.writeln("auto uniqueUri = uriOwner->GetUniquePartUri(uri);")
                w.writeln("if (!uniqueUri) return nullptr;")
                w.writeln("uri = std::move(*uniqueUri);")
                w.writeln("auto relativeTarget = MakeRelativePartUri(parentUri, uri);")
                w.writeln("if (!relativeTarget) return nullptr;")
                w.writeln(f"std::ignore = part->SetUri(uri);")
                if is_variable_content:
                    w.writeln(f'std::ignore = part->SetContentType(std::string(contentType));')
                elif child_part_def and child_part_def.content_type:
                    w.writeln(
                        f"std::ignore = part->SetContentType(std::string({qual_child_type}::kContentType));"
                    )
                w.newline()

                # 5. Get package and register content type
                w.writeln(f"// 5. Get package and register content type")
                if not needs_global_numbering:
                    w.writeln(f"auto* package = GetInternalPackage();")
                w.writeln(f"if (!package) {{ return nullptr; }}")
                if is_variable_content:
                    # <Default Extension="ext" .../>, not an Override.
                    w.writeln(f'if (!ext.empty() && !package->HasDefaultExtension(ext)) {{')
                    w.indent()
                    w.writeln(f'std::ignore = package->RegisterContentType(ext, std::string(contentType));')
                    w.dedent()
                    w.writeln(f"}}")
                elif child_part_def and child_part_def.content_type:
                    w.writeln(
                        f"std::ignore = package->SetPartContentType(uri, std::string({qual_child_type}::kContentType));"
                    )
                w.newline()

                # 6. Store raw pointer before transfer
                w.writeln(f"// 6. Store raw pointer before transferring ownership")
                w.writeln(f"auto* ptr = part.get();")
                w.newline()

                # 7. Add to package
                w.writeln(f"// 7. Add to package (transfers ownership)")
                w.writeln(f"package->AddPart(std::move(part));")
                w.newline()

                # 8. Create relationship
                w.writeln(f"// 8. Create relationship from this part to child part")
                w.writeln(f"std::string rId = GenerateNextRelationshipId();")
                w.writeln(
                    f"CreateRelationship(rId, std::string({qual_child_type}::kRelationshipType), *relativeTarget);"
                )
                w.newline()

                # 9. Register in cache
                w.writeln(f"// 9. Register in cache")
                w.writeln(f"RegisterChildPart(rId, ptr);")
                w.newline()

                # 10. Return
                w.writeln(f"return ptr;")

                w.dedent()
                w.writeln("}")

            w.newline()

    def _write_part_constraints_declaration(self, w: CppWriter, part: Part) -> None:
        """Write GetPartConstraintRules() override declaration in header."""
        w.writeln("// ===== Part Constraint Rules (C# SDK: IPartConstraintFeature) =====")
        w.newline()
        w.write_doc_comment(
            "Returns the constraint rules for child Part relationships.\n"
            "Corresponds to C# SDK PartConstraints table / IPartConstraintFeature.Rules."
        )
        w.writeln(
            "[[nodiscard]] auto GetPartConstraintRules() const noexcept\n"
            "    -> std::span<const PartConstraintRule> override;"
        )

    def _write_data_part_ref_accessors(
        self, w: CppWriter, part: Part, data_refs: list
    ) -> None:
        """Write AddXxxReferenceRelationship() declarations in header."""
        w.writeln("// ===== DataPart Reference Relationships =====")
        w.newline()
        for child in data_refs:
            rel_name = child.name  # e.g. "VideoReferenceRelationship"
            w.write_doc_comment(
                f"Adds a {rel_name} to this part.\n"
                "@param mediaUri URI of the media part within the package.\n"
                "@return Relationship ID of the created relationship."
            )
            w.writeln(f"[[nodiscard]] auto Add{rel_name}(std::string_view mediaUri) -> std::string;")
            w.newline()
            w.write_doc_comment(
                f"Adds a {rel_name} to this part with an explicit ID.\n"
                "@param mediaUri URI of the media part within the package.\n"
                "@param id Explicit relationship ID to use.\n"
                "@return Relationship ID used."
            )
            w.writeln(f"[[nodiscard]] auto Add{rel_name}(std::string_view mediaUri, std::string_view id) -> std::string;")
            w.newline()

    def _write_part_constraints_impl(
        self, w: CppWriter, part: Part, non_data: list
    ) -> None:
        """Generate static PartConstraints array and GetPartConstraintRules() override."""
        w.writeln("namespace {")
        w.newline()
        w.writeln(f"constexpr PartConstraintRule k{part.name}Constraints[] = {{")
        w.indent()
        for child in non_data:
            child_def = self._find_part_definition(child.name)
            rel_type = child_def.relationship_type if child_def else ""
            if not rel_type:
                # Unknown relationship type — emit comment and skip
                w.writeln(f"// TODO: unknown relationship type for {child.name}")
                continue
            # content_type: fill only if HasFixedContent and child has a known content type
            content_type = ""
            if child.has_fixed_content and child_def and child_def.content_type:
                content_type = child_def.content_type
            is_req = "true" if child.min_occurs_is_non_zero else "false"
            max_occ = "true" if child.max_occurs_greater_than_one else "false"
            ver = _office_version_to_cpp(child_def.version if child_def else OfficeVersion.Office2007)
            w.writeln(
                f'{{ "{rel_type}", "{content_type}", {is_req}, {max_occ}, {ver} }},'
            )
        w.dedent()
        w.writeln("};")
        w.newline()
        w.writeln("} // anonymous namespace")
        w.newline()
        w.writeln(
            f"auto {part.name}::GetPartConstraintRules() const noexcept\n"
            f"    -> std::span<const PartConstraintRule> {{"
        )
        w.indent()
        w.writeln(f"return k{part.name}Constraints;")
        w.dedent()
        w.writeln("}")

    def _write_data_part_ref_impls(
        self, w: CppWriter, part: Part, data_refs: list
    ) -> None:
        """Generate AddXxxReferenceRelationship() implementations."""
        for child in data_refs:
            rel_name = child.name
            rel_type_uri = _DATA_PART_REF_RELATIONSHIP_TYPES[rel_name]

            w.writeln(
                f"auto {part.name}::Add{rel_name}(std::string_view mediaUri) -> std::string {{"
            )
            w.indent()
            w.writeln(f'constexpr std::string_view kRelType = "{rel_type_uri}";')
            w.writeln("std::string rId = GenerateNextRelationshipId();")
            w.writeln("CreateRelationship(rId, kRelType, mediaUri);")
            w.writeln("return rId;")
            w.dedent()
            w.writeln("}")
            w.newline()

            w.writeln(
                f"auto {part.name}::Add{rel_name}(std::string_view mediaUri, std::string_view id) -> std::string {{"
            )
            w.indent()
            w.writeln(f'constexpr std::string_view kRelType = "{rel_type_uri}";')
            w.writeln("std::string rIdStr(id);")
            w.writeln("CreateRelationship(rIdStr, kRelType, mediaUri);")
            w.writeln("return rIdStr;")
            w.dedent()
            w.writeln("}")
            w.newline()

    def _write_version_check_impl(self, w: CppWriter, part: Part) -> None:
        """Write version check implementation."""
        w.writeln(
            f"auto {part.name}::IsInVersion(FileFormatVersions version) const -> bool {{"
        )
        w.writeln(f"    return version >= FileFormatVersions::{part.version.value};")
        w.writeln("}")

    def _write_package_factory_methods(self, w: CppWriter, package: Part) -> None:
        """Write package factory method declarations."""
        w.write_doc_comment(
            f"Creates a new {package.name}.",
            params={"path": "File path to create"},
            returns="Unique pointer to the new package",
        )
        w.writeln(
            f"[[nodiscard]] static auto Create(const std::filesystem::path& path) "
            f"-> std::unique_ptr<{package.name}>;"
        )
        w.newline()

        w.write_doc_comment(
            f"Opens an existing {package.name}.",
            params={
                "path": "File path to open",
                "editable": "Whether to open for editing",
            },
            returns="Unique pointer to the opened package",
        )
        w.writeln(
            f"[[nodiscard]] static auto Open(const std::filesystem::path& path, "
            f"bool editable = false) -> std::expected<std::unique_ptr<{package.name}>, PackageError>;"
        )

    def _write_main_part_accessor(self, w: CppWriter, package: Part) -> None:
        """Write main part accessor declaration."""
        for child in package.children:
            # Check if this is the main part (MinOccursIsNonZero indicates required main part)
            if child.min_occurs_is_non_zero:
                w.write_doc_comment(
                    f"Gets the {child.api_name}.",
                    returns=f"Pointer to {child.name} or nullptr",
                )
                w.writeln(f"[[nodiscard]] auto Get{child.api_name}() -> {child.name}*;")
                w.newline()
                break

    def _write_add_main_part_method(self, w: CppWriter, package: Part) -> None:
        """Write Add main part method declaration."""
        for child in package.children:
            # Check if this is the main part (MinOccursIsNonZero indicates required main part)
            if child.min_occurs_is_non_zero:
                w.write_doc_comment(
                    f"Adds a new {child.api_name}.",
                    returns=f"Pointer to the added {child.name}",
                )
                w.writeln(f"auto Add{child.api_name}() -> {child.name}*;")
                break

    def _write_private_package_helpers(self, w: CppWriter, package: Part) -> None:
        """Write private helper method declarations for packages."""
        # Find main part (indicated by MinOccursIsNonZero)
        for child in package.children:
            if child.min_occurs_is_non_zero:
                # Load main part helper
                w.write_brief_comment(f"Load {child.api_name} from package")
                w.writeln(
                    f"auto Load{child.api_name}(std::string_view targetUri) -> {child.name}*;"
                )
                w.newline()

                # EnsureStandardParts helper
                w.write_brief_comment("Ensure all standard parts are present")
                w.writeln(f"void EnsureStandardParts({child.name}* mainPart);")
                break

    def _write_package_factory_impls(self, w: CppWriter, package: Part) -> None:
        """Write package factory implementations."""
        w.writeln(
            f"auto {package.name}::Create(const std::filesystem::path& /*path*/) "
            f"-> std::unique_ptr<{package.name}> {{"
        )
        w.indent()
        w.writeln(
            "// TODO: Implement package creation when OpenXmlPackage is fully implemented"
        )
        w.writeln("return nullptr;")
        w.dedent()
        w.writeln("}")
        w.newline()

        w.writeln(
            f"auto {package.name}::Open(const std::filesystem::path& /*path*/, bool /*editable*/) "
            f"-> std::expected<std::unique_ptr<{package.name}>, PackageError> {{"
        )
        w.indent()
        w.writeln(
            "// TODO: Implement package opening when OpenXmlPackage is fully implemented"
        )
        w.writeln("return std::unexpected(PackageError::InvalidFormat);")
        w.dedent()
        w.writeln("}")

    def _write_main_part_accessor_impl(self, w: CppWriter, package: Part) -> None:
        """Write main part accessor implementation."""
        for child in package.children:
            # Check if this is the main part (MinOccursIsNonZero indicates required main part)
            if child.min_occurs_is_non_zero:
                w.writeln(
                    f"auto {package.name}::Get{child.api_name}() -> {child.name}* {{"
                )
                w.writeln("    // TODO: Implement main part access")
                w.writeln("    return nullptr;")
                w.writeln("}")
                break
