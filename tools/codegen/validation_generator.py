"""
Validation Metadata Generator

Generates complete validation metadata from ECMA-376 schema data,
enabling schema-driven validation that covers all 4,331+ element types.

This generator extracts:
1. Required attributes from Validator definitions
2. Child element order from Particle Sequence definitions
3. Cardinality constraints from Particle Occurs definitions
4. ID attribute types for uniqueness validation
5. Required namespaces for each document type

The generated metadata replaces hand-maintained tables, ensuring:
- Complete coverage of all elements
- Direct alignment with ECMA-376 specification
- Automatic updates when schema changes
"""

import os
import re
from pathlib import Path

from typing import Dict, List, Tuple, Set, Optional, Any
from dataclasses import dataclass, field

from .output import write_if_changed
from .models import (
    SchemaType, SchemaAttribute, SchemaNamespace,
    Particle, ParticleType, Validator,
    TypedQName, QName, NamespaceInfo, OfficeVersion
)
from .loaders import GeneratorContext
from .cpp_writer import CppWriter


# =============================================================================
# Metadata Extraction Data Structures
# =============================================================================

@dataclass
class RequiredAttributeEntry:
    """Entry for required attribute metadata."""
    namespace_uri: str
    local_name: str
    required_attributes: List[str]
    # Parent local names that host THIS schema type under the same local_name.
    # Empty = the local_name is unambiguous; non-empty = the entry is emitted
    # once per parent so the runtime can distinguish same-named elements in
    # different contexts (e.g. w:spacing in w:pPr vs w:rPr).
    parent_local_names: List[str] = field(default_factory=list)


@dataclass
class ChildOrderEntry:
    """Entry for child element order metadata (Sequence particles)."""
    namespace_uri: str
    local_name: str
    child_order: List[str]  # List of child local names in order


@dataclass
class CardinalityEntry:
    """Entry for cardinality constraint metadata."""
    parent_namespace_uri: str
    parent_local_name: str
    child_local_name: str
    min_occurs: int
    max_occurs: int  # -1 for unbounded


@dataclass
class VersionedParticleEntry:
    """A parent-child particle rule selected by target Office version."""
    parent_namespace_uri: str
    parent_local_name: str
    child_local_name: str
    min_occurs: int
    max_occurs: int
    min_version: OfficeVersion


@dataclass
class NamespaceVersionEntry:
    """Earliest Office version that understands a schema namespace."""
    namespace_uri: str
    min_version: OfficeVersion


@dataclass
class ChoiceParticleEntry:
    """Entry for choice particle metadata."""
    namespace_uri: str
    local_name: str
    choice_options: List[str]  # List of allowed child element local names


@dataclass
class IdAttributeEntry:
    """Entry for ID attribute type (for uniqueness validation)."""
    namespace_uri: str
    local_name: str
    id_attribute_name: str
    id_type: str  # e.g., "bookmark", "sdt", "comment", etc.


@dataclass
class RequiredNamespaceEntry:
    """Entry for required namespaces per document type."""
    document_type: str  # e.g., "document", "worksheet", "presentation"
    required_namespaces: List[str]  # List of namespace URIs


@dataclass
class AttributeFacetEntry:
    """D2: schema-driven attribute facet for value validation.

    Keyed by (namespace, element, attribute). Carries the facets extracted from
    the attribute's StringValidator/NumberValidator arguments: Pattern (regex),
    MinLength/MaxLength, IsNonNegative. Replaces handwritten per-element format
    heuristics in SchemaValidator::ValidateAttributeValues with a table-driven
    check. Enum membership is handled separately (kEnumFacets, future).

    parent_local_names: same-named elements in different contexts carry
    different facets (w:name as CT_StyleName — pattern-only — vs w:name as
    CT_FFName — MaxLength 20). When set, the table writer emits one
    parent-scoped row per parent so the runtime can disambiguate.
    """
    namespace_uri: str
    element_local_name: str
    attribute_local_name: str
    pattern: str = ""
    min_length: Optional[int] = None
    max_length: Optional[int] = None
    is_non_negative: bool = False
    parent_local_names: List[str] = field(default_factory=list)


@dataclass
class RelationshipAttrCheckEntry:
    """D1: relationship-type schematron rule for a single element attribute.

    Translates the subset of ECMA-376 schematrons of the form::

        document(rels)//r:Relationship[@Id = current()/@ATTR]/@Type = 'URI'

    i.e. an element's attribute must reference an r:Relationship whose @Type
    equals a fixed URI. These are the only schematrons enforceable from
    metadata alone at part level (relationship existence/type check). The other
    ~921 schematrons need XPath aggregation, regex, or cross-part lookups and
    remain unenforced (deferred).
    """
    namespace_uri: str
    element_local_name: str
    attribute_local_name: str  # local name, no prefix (e.g. "id", "href")
    relationship_type_uri: str


@dataclass
class ValidationMetadata:
    """Complete validation metadata extracted from schema."""
    required_attributes: List[RequiredAttributeEntry] = field(default_factory=list)
    child_orders: List[ChildOrderEntry] = field(default_factory=list)
    choice_particles: List[ChoiceParticleEntry] = field(default_factory=list)
    cardinalities: List[CardinalityEntry] = field(default_factory=list)
    versioned_particles: List[VersionedParticleEntry] = field(default_factory=list)
    namespace_versions: List[NamespaceVersionEntry] = field(default_factory=list)
    id_attributes: List[IdAttributeEntry] = field(default_factory=list)
    required_namespaces: List[RequiredNamespaceEntry] = field(default_factory=list)
    attribute_facets: List[AttributeFacetEntry] = field(default_factory=list)
    relationship_attr_checks: List[RelationshipAttrCheckEntry] = field(default_factory=list)


# =============================================================================
# Metadata Extraction Functions
# =============================================================================

def extract_required_attributes(schema_type: SchemaType, namespace_uri: str,
                                context: Optional["GeneratorContext"] = None) -> Optional[RequiredAttributeEntry]:
    """
    Extract required attributes from a SchemaType, walking the inheritance chain.

    An attribute is required if it has a RequiredValidator in its validators list.
    D3: required attributes inherited from a generated base class are accumulated
    into the derived element's entry (previously only the element's OWN required
    attributes were captured, so 313 derived classes silently dropped inherited
    required attributes -- e.g. a CT_Border-derived element losing a required
    w:val). The base chain is resolved same-namespace first (matching the Clone
    inheritance-chain convention); unresolved bases stop the walk conservatively.

    S2 (thorough fix): same-named elements in DIFFERENT contexts carry
    different required sets (w:spacing as paragraph spacing CT_Spacing has no
    required attrs; w:spacing inside w:rPr as CT_ShortTwipsMeasure requires
    w:val). The runtime lookup is keyed by (ns, local_name, parent_local_name)
    when the name is ambiguous, so this function records the parent local
    names that host this exact schema type.
    """
    required: List[str] = []

    def collect_own(t: SchemaType) -> None:
        for attr in t.attributes:
            for validator in attr.validators:
                if validator.name == "RequiredValidator":
                    attr_name = attr.qname.name
                    if attr_name and attr_name not in required:
                        required.append(attr_name)
                    break

    # Own layer first.
    collect_own(schema_type)

    # Walk the generated base chain (same as the Clone CopyAttributesTo chain).
    if context is not None:
        core_bases = {
            "OpenXmlCompositeElement", "OpenXmlLeafElement",
            "OpenXmlLeafTextElement", "OpenXmlElement", "OpenXmlPartRootElement",
        }
        seen = {schema_type.class_name}
        current = schema_type
        while True:
            base = context.get_base_class(current)
            if not base or base in core_bases or base in seen:
                break
            base_t = context.loader.get_type_by_class(current.name.qname.prefix, base)
            if base_t is None:
                # Same-namespace lookup failed; stop conservatively rather than
                # guessing a cross-namespace base.
                break
            seen.add(base_t.class_name)
            collect_own(base_t)
            current = base_t

    # S2: which parent local names host THIS type (reverse index over the
    # Children lists of every schema type in the same namespace). The match is
    # on the FULL child QName (prefix + local), so w:pPr's CT_Spacing/w:spacing
    # never counts as a parent of CT_ShortTwipsMeasure/w:spacing even though
    # both share the local name "spacing".
    parent_locals: List[str] = []
    if context is not None:
        wanted = str(schema_type.name)  # full typed QName, e.g. "w:CT_Spacing/w:spacing"
        for other in context.loader.get_all_schema_namespaces().values():
            for parent_t in other.types:
                for child in parent_t.children:
                    if str(child.name) == wanted:
                        p_local = parent_t.name.qname.name
                        if p_local not in parent_locals:
                            parent_locals.append(p_local)

    # A type with NO required attributes must still produce an entry when its
    # local name is shared with a type that HAS required attributes (S2):
    # the empty entry is what lets the table generation detect the conflict
    # and emit parent-scoped rows. Entries with no required attrs and no
    # same-name conflict are filtered by the table writer (not here).
    return RequiredAttributeEntry(
        namespace_uri=namespace_uri,
        local_name=schema_type.name.qname.name,
        required_attributes=required,
        parent_local_names=parent_locals,
    )


def extract_child_order(schema_type: SchemaType, namespace_uri: str) -> Optional[ChildOrderEntry]:
    """
    Extract child element order from a SchemaType with Sequence particle.

    Only Sequence particles enforce order; Choice and All particles don't.
    """
    if not schema_type.particle:
        return None

    if schema_type.particle.kind != ParticleType.Sequence:
        return None

    child_order = []
    _collect_element_names(schema_type.particle, child_order, include_choice=False)

    if not child_order:
        return None

    return ChildOrderEntry(
        namespace_uri=namespace_uri,
        local_name=schema_type.name.qname.name,
        child_order=child_order
    )


def extract_choice_particles(schema_type: SchemaType, namespace_uri: str) -> Optional[ChoiceParticleEntry]:
    """
    Extract choice particle options from a SchemaType with Choice particle.

    Choice particles allow any of the specified child elements in any order.
    """
    if not schema_type.particle:
        return None

    if schema_type.particle.kind != ParticleType.Choice:
        return None

    choice_options = []
    _collect_element_names(schema_type.particle, choice_options)

    if not choice_options:
        return None

    return ChoiceParticleEntry(
        namespace_uri=namespace_uri,
        local_name=schema_type.name.qname.name,
        choice_options=choice_options
    )


def _collect_element_names(particle: Particle, result: List[str], include_choice: bool = True) -> None:
    """Recursively collect element names from a particle tree.

    ORDER SEMANTICS (S4 fix):
    - ORDER tables (`include_choice=False`): Sequence/Group preserve order;
      a Choice branch contributes only its FIRST member as a slot placeholder
      (all choice members share one position). This keeps real ordering
      constraints (wsp: bodyPr must follow the txbx/linkedTxbx choice) while
      never flagging two choice alternatives against each other (schemeClr's
      28-element Choice must not constrain satMod vs lumMod order). The
      choice TABLE validates membership of every alternative.
    - CHOICE tables (`include_choice=True`): every element in the tree is
      collected — the members ARE the options to validate against.
    """
    if particle.kind == ParticleType.Element:
        # Extract local name from TypedQName
        local_name = particle.name.qname.name
        if local_name and local_name not in result:
            result.append(local_name)
    elif particle.kind in (ParticleType.Sequence, ParticleType.Group):
        for item in particle.items:
            _collect_element_names(item, result, include_choice)
    elif particle.kind in (ParticleType.Choice, ParticleType.All):
        if include_choice:
            for item in particle.items:
                _collect_element_names(item, result, include_choice)
        elif particle.items:
            # Order table: first member only (shared slot).
            _collect_element_names(particle.items[0], result, include_choice)


def _particle_bounds(particle: Particle, version: OfficeVersion) -> Dict[str, Tuple[int, int]]:
    """Project the particle tree to per-child count bounds for one version.

    Sequence/All/Group add sibling counts; Choice takes alternative bounds.
    Every compositor then multiplies by its own repetition range. These are
    marginal count bounds, not a replacement for validating order or choices.
    """
    if version < particle.initial_version:
        return {}
    occurrences = [o for o in particle.occurs if o.version <= version]
    if particle.occurs and not occurrences:
        return {}
    occurrence = max(occurrences, key=lambda o: list(OfficeVersion).index(o.version)) if occurrences else None
    own_min = occurrence.min if occurrence else 1
    own_max = (-1 if occurrence.max == 0 else occurrence.max) if occurrence else 1

    if particle.kind == ParticleType.Element:
        name = particle.name.qname.name
        return {name: (own_min, own_max)} if name else {}

    branches = [_particle_bounds(child, version) for child in particle.items
                if child.initial_version <= version]
    names = sorted({name for branch in branches for name in branch})
    result = {}
    for name in names:
        bounds = [branch.get(name, (0, 0)) for branch in branches]
        minima, maxima = zip(*bounds)
        if particle.kind == ParticleType.Choice:
            minimum = min(minima)
            maximum = -1 if -1 in maxima else max(maxima)
        else:
            minimum = sum(minima)
            maximum = -1 if -1 in maxima else sum(maxima)
        effective_max = 0 if maximum == 0 else (-1 if -1 in (maximum, own_max) else maximum * own_max)
        result[name] = (minimum * own_min, effective_max)
    return result


def extract_versioned_particles(schema_type: SchemaType, namespace_uri: str) -> List[VersionedParticleEntry]:
    """Emit a count-bound record only when a child's effective bounds change."""
    if not schema_type.particle:
        return []
    result: List[VersionedParticleEntry] = []
    previous: Dict[str, Tuple[int, int]] = {}
    for version in OfficeVersion:
        bounds = _particle_bounds(schema_type.particle, version)
        for child_name, (minimum, maximum) in bounds.items():
            if previous.get(child_name) != (minimum, maximum):
                result.append(VersionedParticleEntry(
                    namespace_uri, schema_type.name.qname.name, child_name,
                    minimum, maximum, version))
        previous = bounds
    return result


def extract_cardinalities(schema_type: SchemaType, namespace_uri: str) -> List[CardinalityEntry]:
    """Legacy fallback uses each child's earliest supported effective bounds.

    Both metadata tables deliberately share the same particle interpretation.
    """
    result: Dict[str, CardinalityEntry] = {}
    for entry in extract_versioned_particles(schema_type, namespace_uri):
        result.setdefault(entry.child_local_name, CardinalityEntry(
            entry.parent_namespace_uri, entry.parent_local_name, entry.child_local_name,
            entry.min_occurs, entry.max_occurs))
    return list(result.values())


def extract_id_attributes(schema_type: SchemaType, namespace_uri: str) -> List[IdAttributeEntry]:
    """
    Extract ID attribute information for uniqueness validation (schema-driven).

    An attribute is an ID when its local name is ``id`` (e.g. w:id, r:id, or a
    bare ``id``). The id_type bucket is the element's own local name -- D7
    removed the previous hardcoded element->category mapping (which only knew 10
    elements); any element carrying an ``id`` attribute is now detected.
    """
    result = []
    local_name = schema_type.name.qname.name

    for attr in schema_type.attributes:
        # Normalize to the local part (strip any "prefix:" shape) and treat as
        # an ID when it is exactly "id".
        attr_local = attr.qname.name.split(":")[-1]
        if attr_local == "id":
            result.append(IdAttributeEntry(
                namespace_uri=namespace_uri,
                local_name=local_name,
                id_attribute_name="id",
                id_type=local_name
            ))

    return result


def extract_attribute_facets(schema_type: SchemaType, namespace_uri: str,
                             context: Optional["GeneratorContext"] = None) -> List[AttributeFacetEntry]:
    """D2: extract schema-driven value facets for each attribute.

    Walks each attribute's validators and collects Pattern/MinLength/MaxLength
    (from StringValidator) and IsNonNegative (from NumberValidator). Only
    attributes that carry at least one facet are emitted, so the table stays
    compact. Enum membership facets are out of scope here (separate table).

    UNION SEMANTICS (S3 fix): an attribute's validators can be a union of
    alternatives — e.g. w:before is `NumberValidator(ST_TwipsMeasure) |
    StringValidator(pattern "[0-9]+(...)?(mm|cm|in|pt|pc|pi)")` where ANY
    member may match. The first validator is the O12 (Office 2007) baseline
    and must win: extracting the union's later StringValidator pattern and
    enforcing it as the ONLY pattern made every plain twips integer
    (before="160") a false Sch_InvalidAttributeValue. We therefore only take
    facets from the FIRST validator; multi-validator attributes keep no
    pattern unless the baseline itself declares one.
    """
    result: List[AttributeFacetEntry] = []
    element_local = schema_type.name.qname.name

    for attr in schema_type.attributes:
        attr_local = attr.qname.name.split(":")[-1]
        entry = AttributeFacetEntry(
            namespace_uri=namespace_uri,
            element_local_name=element_local,
            attribute_local_name=attr_local,
        )
        has_facet = False
        # Only the FIRST validator (union baseline) contributes facets.
        if attr.validators:
            validator = attr.validators[0]
            for arg in validator.arguments:
                # Argument.name is the facet name; .value is a string.
                if arg.name == "Pattern" and arg.value:
                    entry.pattern = arg.value
                    has_facet = True
                elif arg.name == "MinLength":
                    try:
                        entry.min_length = int(arg.value)
                        has_facet = True
                    except (ValueError, TypeError):
                        pass
                elif arg.name == "MaxLength":
                    try:
                        entry.max_length = int(arg.value)
                        has_facet = True
                    except (ValueError, TypeError):
                        pass
                elif arg.name == "IsNonNegative" and arg.value.lower() == "true":
                    entry.is_non_negative = True
                    has_facet = True
        # S5: record the parents that host THIS schema type (full-QName
        # reverse index over Children lists), so same-named elements with
        # different facets (w:name as CT_StyleName vs CT_FFName) get
        # parent-scoped rows instead of first-wins corruption. A type with NO
        # facets still emits an EMPTY parent-scoped row when its name collides
        # with a faceted type — that row is what stops the runtime from
        # falling back to the other context's facets.
        parent_locals: List[str] = []
        if context is not None:
            wanted = str(schema_type.name)
            for other in context.loader.get_all_schema_namespaces().values():
                for parent_t in other.types:
                    for child in parent_t.children:
                        if str(child.name) == wanted:
                            p_local = parent_t.name.qname.name
                            if p_local not in parent_locals:
                                parent_locals.append(p_local)
        entry.parent_local_names = parent_locals
        if has_facet or parent_locals:
            result.append(entry)

    return result


# Regex matching the relationship-type schematron subset (see
# RelationshipAttrCheckEntry). Captures (1) the attribute reference and
# (2) the required Relationship @Type URI.
_REL_CHECK_RE = re.compile(
    r"r:Relationship\[@Id\s*=\s*current\(\)\s*/\s*@([\w:]+)\]\s*/@Type\s*=\s*'([^']+)'"
)


def extract_relationship_attr_checks(
    context: "GeneratorContext",
) -> List[RelationshipAttrCheckEntry]:
    """D1: extract the relationship-type schematron subset.

    Scans every loaded schematron rule for the ``current()/@ATTR ->
    r:Relationship/@Type = 'URI'`` shape and emits one entry per match,
    resolving the element's Context prefix to its namespace URI via the loaded
    namespace table. Attribute prefixes are dropped (local name only) because
    the consumer matches on the attribute's local name regardless of prefix.
    """
    result: List[RelationshipAttrCheckEntry] = []
    loader = context.loader
    for ctx, rules in loader._schematrons.items():
        # Context is "prefix:localName" (e.g. "w:control").
        if ":" not in ctx:
            continue
        e_prefix, e_local = ctx.split(":", 1)
        ns_info = loader.get_namespace_info(e_prefix)
        if not ns_info or not ns_info.uri:
            continue
        for rule in rules:
            test = rule.get("Test", "")
            m = _REL_CHECK_RE.search(test)
            if not m:
                continue
            attr_full = m.group(1)        # e.g. "w:id", "r:id", or "id"
            attr_local = attr_full.split(":")[-1]
            result.append(RelationshipAttrCheckEntry(
                namespace_uri=ns_info.uri,
                element_local_name=e_local,
                attribute_local_name=attr_local,
                relationship_type_uri=m.group(2),
            ))
    return result


# =============================================================================
# Validation Metadata Generator
# =============================================================================

class ValidationGenerator:
    """
    Generates validation metadata C++ files from schema data.

    This generator creates:
    - ValidationMetadata.hpp: Header with metadata table declarations
    - ValidationMetadata.cpp: Implementation with complete metadata tables
    """

    def __init__(self, context: GeneratorContext, output_dir: str):
        self.context = context
        self.output_dir = Path(output_dir)
        self.metadata = ValidationMetadata()

        # Statistics
        self.stats = {
            "total_types": 0,
            "types_with_required_attrs": 0,
            "types_with_child_order": 0,
            "types_with_choice_particles": 0,
            "cardinality_entries": 0,
            "versioned_particle_entries": 0,
            "namespace_version_entries": 0,
            "id_attribute_entries": 0,
            "relationship_attr_check_entries": 0,
        }

    def generate(self) -> Tuple[List[str], List[str]]:
        """
        Generate validation metadata files.

        Returns:
            Tuple of (header_paths, source_paths)
        """
        print("  Extracting validation metadata from schema...")

        # Extract metadata from all schema namespaces
        self._extract_all_metadata()

        # Print statistics
        self._print_statistics()

        # Generate C++ files
        header_path = self._generate_header()
        source_path = self._generate_source()

        return [header_path], [source_path]

    def _extract_all_metadata(self) -> None:
        """Extract validation metadata from all schema namespaces."""
        namespaces = self.context.loader.get_all_schema_namespaces()

        for ns_uri, schema_ns in namespaces.items():
            concrete_versions = [t.version for t in schema_ns.types if not t.is_abstract]
            if concrete_versions:
                min_version = concrete_versions[0]
                for candidate in concrete_versions[1:]:
                    if candidate < min_version:
                        min_version = candidate
                self.metadata.namespace_versions.append(NamespaceVersionEntry(ns_uri, min_version))
                self.stats["namespace_version_entries"] += 1
            for schema_type in schema_ns.types:
                self.stats["total_types"] += 1

                # Skip abstract types
                if schema_type.is_abstract:
                    continue

                # Extract required attributes (D3: walk base chain for inherited required)
                req_attr = extract_required_attributes(schema_type, ns_uri, self.context)
                if req_attr:
                    self.metadata.required_attributes.append(req_attr)
                    self.stats["types_with_required_attrs"] += 1

                # Extract child order (for Sequence particles)
                child_order = extract_child_order(schema_type, ns_uri)
                if child_order:
                    self.metadata.child_orders.append(child_order)
                    self.stats["types_with_child_order"] += 1

                # Extract choice particles
                choice_particle = extract_choice_particles(schema_type, ns_uri)
                if choice_particle:
                    self.metadata.choice_particles.append(choice_particle)
                    self.stats["types_with_choice_particles"] += 1

                # Extract cardinality constraints
                cardinalities = extract_cardinalities(schema_type, ns_uri)
                for entry in cardinalities:
                    self.metadata.cardinalities.append(entry)
                    self.stats["cardinality_entries"] += 1

                versioned_particles = extract_versioned_particles(schema_type, ns_uri)
                self.metadata.versioned_particles.extend(versioned_particles)
                self.stats["versioned_particle_entries"] += len(versioned_particles)

                # Extract ID attributes
                id_attrs = extract_id_attributes(schema_type, ns_uri)
                for entry in id_attrs:
                    self.metadata.id_attributes.append(entry)
                    self.stats["id_attribute_entries"] += 1

                # D2: extract attribute value facets (Pattern/MinLength/MaxLength/IsNonNegative)
                attr_facets = extract_attribute_facets(schema_type, ns_uri, self.context)
                for entry in attr_facets:
                    self.metadata.attribute_facets.append(entry)
                    self.stats["attribute_facet_entries"] = self.stats.get("attribute_facet_entries", 0) + 1

        # D1: extract relationship-type schematron subset (global, not per-type)
        rel_checks = extract_relationship_attr_checks(self.context)
        for entry in rel_checks:
            self.metadata.relationship_attr_checks.append(entry)
        self.stats["relationship_attr_check_entries"] = len(rel_checks)

        # Extract required namespaces for document types
        self._extract_required_namespaces()

    def _extract_required_namespaces(self) -> None:
        """Extract required namespaces for each document type.

        The namespace lists below are derived from the ECMA-376 specification and
        the root element definitions for each major document format.  They represent
        the XML namespaces that a conforming parser must be able to resolve for the
        document to be considered well-formed.

        If a new document format is added (e.g. a future Office extension), extend
        this method by:
          1. Defining a list of required namespace URIs for the new format's root
             element (check the ECMA-376 spec or corresponding C# Part class).
          2. Appending one or more RequiredNamespaceEntry objects to
             self.metadata.required_namespaces with the appropriate document_type
             string (matches the XML root element local name).
        """
        # WordprocessingML document types.
        # Only the root's own namespace is unconditional. Relationships, MC,
        # drawing, and extensions are needed only where used, and can be
        # declared on descendants rather than on the document root.
        wordml_namespaces = [
            "http://schemas.openxmlformats.org/wordprocessingml/2006/main",
        ]

        # All wordml root elements share the same minimal required set.
        for doc_type in ("document", "styles", "numbering", "footnotes", "endnotes"):
            self.metadata.required_namespaces.append(RequiredNamespaceEntry(
                document_type=doc_type,
                required_namespaces=wordml_namespaces
            ))

        # SpreadsheetML
        spreadsheet_namespaces = [
            "http://schemas.openxmlformats.org/spreadsheetml/2006/main",
        ]

        self.metadata.required_namespaces.append(RequiredNamespaceEntry(
            document_type="workbook",
            required_namespaces=spreadsheet_namespaces
        ))

        self.metadata.required_namespaces.append(RequiredNamespaceEntry(
            document_type="worksheet",
            required_namespaces=spreadsheet_namespaces
        ))

        # PresentationML follows the same used-namespace rule.
        presentation_namespaces = [
            "http://schemas.openxmlformats.org/presentationml/2006/main",
        ]

        self.metadata.required_namespaces.append(RequiredNamespaceEntry(
            document_type="presentation",
            required_namespaces=presentation_namespaces
        ))

        self.metadata.required_namespaces.append(RequiredNamespaceEntry(
            document_type="slide",
            required_namespaces=presentation_namespaces
        ))

    def _print_statistics(self) -> None:
        """Print extraction statistics."""
        print(f"    Total types processed: {self.stats['total_types']}")
        print(f"    Types with required attributes: {self.stats['types_with_required_attrs']}")
        print(f"    Types with ordered children (Sequence): {self.stats['types_with_child_order']}")
        print(f"    Types with choice particles: {self.stats['types_with_choice_particles']}")
        print(f"    Cardinality constraint entries: {self.stats['cardinality_entries']}")
        print(f"    Versioned particle entries: {self.stats['versioned_particle_entries']}")
        print(f"    Namespace version entries: {self.stats['namespace_version_entries']}")
        print(f"    ID attribute entries: {self.stats['id_attribute_entries']}")
        print(f"    Relationship-type schematron entries (D1): {self.stats['relationship_attr_check_entries']}")

    def _generate_header(self) -> str:
        """Generate ValidationMetadata.hpp header file."""
        # Create output directory
        header_dir = self.output_dir / "gen_include" / "openxml" / "validation"
        header_dir.mkdir(parents=True, exist_ok=True)

        header_path = header_dir / "ValidationMetadata.hpp"

        w = CppWriter()

        # File header
        w.writeln("/// @file ValidationMetadata.hpp")
        w.writeln("/// @brief Auto-generated validation metadata from ECMA-376 schema")
        w.writeln("///")
        w.writeln("/// DO NOT EDIT - This file is generated by validation_generator.py")
        w.writeln(f"/// Generated from {self.stats['total_types']} schema types")
        w.writeln()
        w.writeln("#pragma once")
        w.writeln()
        w.writeln("#include <string>")
        w.writeln("#include <string_view>")
        w.writeln("#include <vector>")
        w.writeln("#include <unordered_map>")
        w.writeln("#include <utility>")
        w.writeln("#include <optional>")
        w.writeln()
        w.writeln("#include \"openxml/export.hpp\"")
        w.writeln("#include \"openxml/metadata/OfficeVersion.hpp\"")
        w.writeln()

        w.writeln("namespace openxml::validation::metadata {")
        w.writeln()

        # Statistics comment
        w.writeln("// =============================================================================")
        w.writeln("// Generation Statistics")
        w.writeln("// =============================================================================")
        w.writeln(f"// Total schema types: {self.stats['total_types']}")
        w.writeln(f"// Required attribute entries: {self.stats['types_with_required_attrs']}")
        w.writeln(f"// Child order entries (Sequence): {self.stats['types_with_child_order']}")
        w.writeln(f"// Choice particle entries: {self.stats['types_with_choice_particles']}")
        w.writeln(f"// Cardinality entries: {self.stats['cardinality_entries']}")
        w.writeln(f"// Versioned particle entries: {self.stats['versioned_particle_entries']}")
        w.writeln(f"// Namespace version entries: {self.stats['namespace_version_entries']}")
        w.writeln(f"// ID attribute entries: {self.stats['id_attribute_entries']}")
        w.writeln(f"// Relationship-type schematron entries (D1): {self.stats['relationship_attr_check_entries']}")
        w.writeln()

        # Type definitions
        w.writeln("// =============================================================================")
        w.writeln("// Metadata Types")
        w.writeln("// =============================================================================")
        w.writeln()

        w.writeln("/// Required attribute specification")
        w.writeln("struct RequiredAttributeSpec {")
        w.indent()
        w.writeln("std::vector<std::string_view> attributes;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        w.writeln("/// Version-selected parent-child particle constraint")
        w.writeln("struct VersionedParticleSpec {")
        w.indent()
        w.writeln("int min_occurs;")
        w.writeln("int max_occurs;")
        w.writeln("openxml::metadata::OfficeVersion min_version;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        w.writeln("/// Child element order specification (for Sequence particles)")
        w.writeln("struct ChildOrderSpec {")
        w.indent()
        w.writeln("std::vector<std::string_view> order;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        w.writeln("/// Choice particle specification (allowed child options)")
        w.writeln("struct ChoiceParticleSpec {")
        w.indent()
        w.writeln("std::vector<std::string_view> options;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        w.writeln("/// Cardinality constraint (min, max where -1 = unbounded)")
        w.writeln("struct CardinalitySpec {")
        w.indent()
        w.writeln("int min_occurs;")
        w.writeln("int max_occurs;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        w.writeln("/// ID attribute specification")
        w.writeln("struct IdAttributeSpec {")
        w.indent()
        w.writeln("std::string_view attribute_name;")
        w.writeln("std::string_view id_type;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        # D2: attribute value facet specification (schema-driven value checks)
        w.writeln("/// Attribute value facet specification (D2: schema-driven value validation)")
        w.writeln("struct AttributeFacetSpec {")
        w.indent()
        w.writeln("std::string_view attribute_name;")
        w.writeln("std::string_view pattern;       // empty = no pattern constraint")
        w.writeln("int min_length;                 // -1 = unconstrained")
        w.writeln("int max_length;                 // -1 = unconstrained")
        w.writeln("bool is_non_negative;")
        w.dedent()
        w.writeln("};")
        w.writeln()

        # D1: relationship-type schematron check (part-level relationship ref)
        w.writeln("/// Relationship-type schematron check (D1: relationship reference validation)")
        w.writeln("/// One element may carry several such checks (e.g. v:imagedata has 4 image refs).")
        w.writeln("struct RelationshipAttrCheckSpec {")
        w.indent()
        w.writeln("std::string_view attribute_name;       // local name, no prefix (e.g. \"id\")")
        w.writeln("std::string_view relationship_type;    // required r:Relationship @Type URI")
        w.dedent()
        w.writeln("};")
        w.writeln()

        # Function declarations
        w.writeln("// =============================================================================")
        w.writeln("// Metadata Lookup Functions")
        w.writeln("// =============================================================================")
        w.writeln()

        w.writeln("/// Get required attributes for an element")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param local_name The element's local name")
        w.writeln("/// @param parent_local_name The element's parent local name (for")
        w.writeln("///        disambiguating same-named elements in different contexts,")
        w.writeln("///        e.g. w:spacing in w:pPr vs w:rPr); may be empty")
        w.writeln("/// @return Pointer to attribute spec, or nullptr if none required")
        w.writeln("OPENXML_API auto GetRequiredAttributes(std::string_view namespace_uri,")
        w.writeln("                                         std::string_view local_name,")
        w.writeln("                                         std::string_view parent_local_name = {})")
        w.writeln("    -> const RequiredAttributeSpec*;")
        w.writeln()

        w.writeln("/// Get child element order for an element (Sequence particles)")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param local_name The element's local name")
        w.writeln("/// @return Pointer to order spec, or nullptr if no order enforced")
        w.writeln("OPENXML_API auto GetChildOrder(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const ChildOrderSpec*;")
        w.writeln()

        w.writeln("/// Get choice particle options for an element (Choice particles)")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param local_name The element's local name")
        w.writeln("/// @return Pointer to choice spec, or nullptr if not a choice container")
        w.writeln("OPENXML_API auto GetChoiceParticles(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const ChoiceParticleSpec*;")
        w.writeln()

        w.writeln("/// Get cardinality constraint for a parent-child pair")
        w.writeln("/// @param parent_ns Parent element's namespace URI")
        w.writeln("/// @param parent_name Parent element's local name")
        w.writeln("/// @param child_name Child element's local name")
        w.writeln("/// @return Pointer to cardinality spec, or nullptr if unconstrained")
        w.writeln("OPENXML_API auto GetCardinality(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name) -> const CardinalitySpec*;")
        w.writeln()

        w.writeln("/// Get the latest applicable particle rule for a target Office version")
        w.writeln("OPENXML_API auto GetVersionedParticle(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name, openxml::metadata::OfficeVersion target_version)")
        w.writeln("                    -> const VersionedParticleSpec*;")
        w.writeln("/// Get the earliest Office version in which a parent-child particle exists")
        w.writeln("OPENXML_API auto GetParticleMinimumVersion(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name) -> std::optional<openxml::metadata::OfficeVersion>;")
        w.writeln("/// Get the earliest Office version that understands a schema namespace")
        w.writeln("OPENXML_API auto GetNamespaceVersion(std::string_view namespace_uri)")
        w.writeln("                    -> std::optional<openxml::metadata::OfficeVersion>;")
        w.writeln()

        w.writeln("/// Get ID attribute specification for an element")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param local_name The element's local name")
        w.writeln("/// @return Pointer to ID spec, or nullptr if element has no ID attribute")
        w.writeln("OPENXML_API auto GetIdAttribute(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const IdAttributeSpec*;")
        w.writeln()

        # D2: attribute value facets lookup
        w.writeln("/// Get value facets for an attribute of an element (D2)")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param element_name The element's local name")
        w.writeln("/// @param attribute_name The attribute's local name (no prefix)")
        w.writeln("/// @param parent_local_name The element's parent local name (for")
        w.writeln("///        disambiguating same-named elements, e.g. w:name as")
        w.writeln("///        CT_StyleName vs CT_FFName); may be empty")
        w.writeln("/// @return Pointer to facet spec, or nullptr if no facets defined")
        w.writeln("OPENXML_API auto GetAttributeFacets(std::string_view namespace_uri, std::string_view element_name,")
        w.writeln("                        std::string_view attribute_name, std::string_view parent_local_name)")
        w.writeln("                        -> const AttributeFacetSpec*;")
        w.writeln()

        # D1: relationship-type checks lookup (one element -> N checks)
        w.writeln("/// Get relationship-type checks for an element (D1)")
        w.writeln("/// @param namespace_uri The element's namespace URI")
        w.writeln("/// @param element_name The element's local name")
        w.writeln("/// @return Pointer to the check list, or nullptr if the element has no such rule")
        w.writeln("OPENXML_API auto GetRelationshipAttrChecks(std::string_view namespace_uri, std::string_view element_name)")
        w.writeln("    -> const std::vector<RelationshipAttrCheckSpec>*;")
        w.writeln()

        w.writeln("/// Get required namespaces for a document type")
        w.writeln("/// @param document_type The document type (e.g., \"document\", \"worksheet\")")
        w.writeln("/// @return Vector of required namespace URIs")
        w.writeln("OPENXML_API auto GetRequiredNamespaces(std::string_view document_type)")
        w.writeln("    -> const std::vector<std::string_view>*;")
        w.writeln()

        w.writeln("}  // namespace openxml::validation::metadata")
        w.writeln()

        # Write file
        write_if_changed(header_path, w.get_output())

        return str(header_path)

    def _generate_source(self) -> str:
        """Generate ValidationMetadata.cpp source file."""
        # Create output directory
        source_dir = self.output_dir / "gen_src" / "openxml" / "validation"
        source_dir.mkdir(parents=True, exist_ok=True)

        source_path = source_dir / "ValidationMetadata.cpp"

        w = CppWriter()

        # File header
        w.writeln("/// @file ValidationMetadata.cpp")
        w.writeln("/// @brief Auto-generated validation metadata implementation")
        w.writeln("///")
        w.writeln("/// DO NOT EDIT - This file is generated by validation_generator.py")
        w.writeln()
        w.writeln('#include "openxml/validation/ValidationMetadata.hpp"')
        w.writeln()
        w.writeln("#include <string>")
        w.writeln("#include <array>")
        w.writeln("#include <algorithm>")
        w.writeln("#include <cstdint>")
        w.writeln("#include <unordered_map>")
        w.writeln()

        w.writeln("namespace openxml::validation::metadata {")
        w.writeln()
        w.writeln("namespace {")
        w.writeln()

        # Generate shared symbol pools and compact particle tables first; the
        # remaining compact validation tables reference these pools.
        self._generate_compact_symbol_and_particle_tables(w)

        # Generate required attributes table
        self._generate_required_attributes_table(w)

        # Generate child order table
        self._generate_child_order_table(w)

        # Generate choice particles table
        self._generate_choice_particles_table(w)

        # Generate ID attributes table
        self._generate_id_attributes_table(w)

        # D2: attribute value facets table
        self._generate_attribute_facets_table(w)

        # D1: relationship-type schematron checks table
        self._generate_relationship_attr_checks_table(w)

        # Generate required namespaces table
        self._generate_required_namespaces_table(w)

        w.writeln("}  // namespace")
        w.writeln()

        # Generate lookup functions
        self._generate_lookup_functions(w)

        w.writeln("}  // namespace openxml::validation::metadata")
        w.writeln()

        # Write file
        write_if_changed(source_path, w.get_output())

        return str(source_path)

    def _generate_required_attributes_table(self, w: CppWriter) -> None:
        """Generate compact required-attribute records."""
        w.writeln("// =============================================================================")
        w.writeln("// Required Attributes Table")
        w.writeln("// =============================================================================")
        w.writeln()

        _, _, namespace_ids, local_name_ids, _ = self._validation_symbol_pools()
        by_namespace: Dict[str, List[RequiredAttributeEntry]] = {}
        for entry in self.metadata.required_attributes:
            if entry.namespace_uri not in by_namespace:
                by_namespace[entry.namespace_uri] = []
            by_namespace[entry.namespace_uri].append(entry)

        rows: Dict[Tuple[str, str, Optional[str]], RequiredAttributeEntry] = {}
        for ns_uri in sorted(by_namespace.keys()):
            entries = by_namespace[ns_uri]
            # S2 (thorough): same local_name may be hosted by multiple schema
            # types with DIFFERENT required sets (w:spacing in w:pPr vs w:rPr).
            # Group by local_name; when a local name has conflicting entries we
            # emit one row PER PARENT local name (key ns:local\0parent) so the
            # runtime can disambiguate by the element's actual parent. A
            # local name whose entries all agree stays a single plain row.
            by_local: Dict[str, List[RequiredAttributeEntry]] = {}
            for entry in entries:
                by_local.setdefault(entry.local_name, []).append(entry)

            for local_name in sorted(by_local.keys()):
                group = by_local[local_name]
                # Drop entries that carry no required attributes AND no
                # parent-scoped rows of their own (pure noise: nothing to
                # enforce). Entries with an empty set but parent locals DO
                # matter — they are the "no required attrs in this context"
                # half of a conflict.
                meaningful = [e for e in group if e.required_attributes or e.parent_local_names]
                if not meaningful:
                    continue
                group = meaningful
                req_sets = {tuple(sorted(e.required_attributes)) for e in group}
                if len(req_sets) == 1:
                    rows[(ns_uri, local_name, None)] = group[0]
                    continue
                # Conflicting contexts: emit per-parent rows. A parent with no
                # known host mapping falls back to the plain key (so a child
                # under an unmapped parent still validates conservatively).
                for e in group:
                    if not e.parent_local_names:
                        rows.setdefault((ns_uri, local_name, None), e)
                        continue
                    for p in sorted(e.parent_local_names):
                        rows[(ns_uri, local_name, p)] = e

        ordered_rows = sorted(
            rows.items(),
            key=lambda item: (
                namespace_ids[item[0][0]],
                local_name_ids[item[0][1]],
                local_name_ids[item[0][2]] if item[0][2] is not None else 0xFFFF,
            ),
        )
        w.writeln(f"const std::array<CompactRequiredAttributeRecord, {len(ordered_rows)}> "
                  "kRequiredAttributeRecords = {{")
        w.indent()
        for (namespace_uri, local_name, parent_name), entry in ordered_rows:
            parent_id = local_name_ids[parent_name] if parent_name is not None else 0xFFFF
            attrs = ", ".join(
                f"kLocalNamePool[{local_name_ids[name]}]" for name in entry.required_attributes
            )
            w.writeln(
                "{{%d, %d, %d}, {{%s}}}," % (
                    namespace_ids[namespace_uri], local_name_ids[local_name], parent_id, attrs
                )
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_child_order_table(self, w: CppWriter) -> None:
        """Generate compact child-order records."""
        w.writeln("// =============================================================================")
        w.writeln("// Child Element Order Table (Sequence particles only)")
        w.writeln("// =============================================================================")
        w.writeln()

        # Group by namespace
        by_namespace: Dict[str, List[ChildOrderEntry]] = {}
        for entry in self.metadata.child_orders:
            if entry.namespace_uri not in by_namespace:
                by_namespace[entry.namespace_uri] = []
            by_namespace[entry.namespace_uri].append(entry)

        _, _, namespace_ids, local_name_ids, _ = self._validation_symbol_pools()
        rows: Dict[Tuple[int, int], ChildOrderEntry] = {}
        for entry in self.metadata.child_orders:
            key = (namespace_ids[entry.namespace_uri], local_name_ids[entry.local_name])
            rows.setdefault(key, entry)

        ordered_rows = sorted(rows.items())
        w.writeln(f"const std::array<CompactChildOrderRecord, {len(ordered_rows)}> kChildOrderRecords = {{{{")
        w.indent()
        for key, entry in ordered_rows:
            children = ", ".join(
                f"kLocalNamePool[{local_name_ids[name]}]" for name in entry.child_order
            )
            w.writeln("{{%d, %d}, {{%s}}}," % (key[0], key[1], children))
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_choice_particles_table(self, w: CppWriter) -> None:
        """Generate compact choice-particle records."""
        w.writeln("// =============================================================================")
        w.writeln("// Choice Particles Table")
        w.writeln("// =============================================================================")
        w.writeln()

        # Group by namespace
        by_namespace: Dict[str, List[ChoiceParticleEntry]] = {}
        for entry in self.metadata.choice_particles:
            if entry.namespace_uri not in by_namespace:
                by_namespace[entry.namespace_uri] = []
            by_namespace[entry.namespace_uri].append(entry)

        _, _, namespace_ids, local_name_ids, _ = self._validation_symbol_pools()
        rows: Dict[Tuple[int, int], ChoiceParticleEntry] = {}
        for entry in self.metadata.choice_particles:
            key = (namespace_ids[entry.namespace_uri], local_name_ids[entry.local_name])
            rows.setdefault(key, entry)

        ordered_rows = sorted(rows.items())
        w.writeln(f"const std::array<CompactChoiceParticleRecord, {len(ordered_rows)}> "
                  "kChoiceParticleRecords = {{")
        w.indent()
        for key, entry in ordered_rows:
            options = ", ".join(
                f"kLocalNamePool[{local_name_ids[name]}]" for name in entry.choice_options
            )
            w.writeln("{{%d, %d}, {{%s}}}," % (key[0], key[1], options))
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _validation_symbol_pools(self):
        """Build deterministic pools shared by compact validation tables."""
        namespaces = {
            entry.parent_namespace_uri for entry in self.metadata.cardinalities
        } | {
            entry.parent_namespace_uri for entry in self.metadata.versioned_particles
        } | {
            entry.namespace_uri for entry in self.metadata.namespace_versions
        } | {
            entry.namespace_uri for entry in self.metadata.required_attributes
        } | {
            entry.namespace_uri for entry in self.metadata.child_orders
        } | {
            entry.namespace_uri for entry in self.metadata.attribute_facets
        } | {
            entry.namespace_uri for entry in self.metadata.relationship_attr_checks
        } | {
            entry.namespace_uri for entry in self.metadata.choice_particles
        } | {
            entry.namespace_uri for entry in self.metadata.id_attributes
        } | {
            namespace_uri
            for entry in self.metadata.required_namespaces
            for namespace_uri in entry.required_namespaces
        }
        local_names = {
            name
            for entry in self.metadata.cardinalities
            for name in (entry.parent_local_name, entry.child_local_name)
        } | {
            name
            for entry in self.metadata.versioned_particles
            for name in (entry.parent_local_name, entry.child_local_name)
        }
        for entry in self.metadata.required_attributes:
            local_names.add(entry.local_name)
            local_names.update(entry.required_attributes)
            local_names.update(entry.parent_local_names)
        for entry in self.metadata.child_orders:
            local_names.add(entry.local_name)
            local_names.update(entry.child_order)
        for entry in self.metadata.attribute_facets:
            local_names.add(entry.element_local_name)
            local_names.add(entry.attribute_local_name)
            local_names.update(entry.parent_local_names)
        for entry in self.metadata.relationship_attr_checks:
            local_names.add(entry.element_local_name)
            local_names.add(entry.attribute_local_name)
        for entry in self.metadata.choice_particles:
            local_names.add(entry.local_name)
            local_names.update(entry.choice_options)
        for entry in self.metadata.id_attributes:
            local_names.add(entry.local_name)
            local_names.add(entry.id_attribute_name)

        values = {entry.pattern for entry in self.metadata.attribute_facets}
        values.update(entry.relationship_type_uri for entry in self.metadata.relationship_attr_checks)
        values.update(entry.id_type for entry in self.metadata.id_attributes)
        namespace_pool = sorted(namespaces)
        local_name_pool = sorted(local_names)
        value_pool = sorted(values)
        if any(len(pool) > 0xFFFF for pool in (namespace_pool, local_name_pool, value_pool)):
            raise ValueError("Validation metadata symbol pool exceeds uint16_t capacity")
        return (
            namespace_pool,
            local_name_pool,
            {value: index for index, value in enumerate(namespace_pool)},
            {value: index for index, value in enumerate(local_name_pool)},
            {value: index for index, value in enumerate(value_pool)},
        )

    def _generate_compact_symbol_and_particle_tables(self, w: CppWriter) -> None:
        """Generate shared symbol pools and compact particle lookup tables."""
        w.writeln("// =============================================================================")
        w.writeln("// Compact Particle Validation Metadata")
        w.writeln("// =============================================================================")
        w.writeln()

        namespaces, local_names, namespace_ids, local_name_ids, value_ids = self._validation_symbol_pools()
        values = [None] * len(value_ids)
        for value, value_id in value_ids.items():
            values[value_id] = value
        document_types = sorted({entry.document_type for entry in self.metadata.required_namespaces})
        if len(document_types) > 0xFFFF:
            raise ValueError("Validation metadata document-type pool exceeds uint16_t capacity")

        cardinality_by_key: Dict[Tuple[int, int, int], CardinalityEntry] = {}
        for entry in self.metadata.cardinalities:
            key = (
                namespace_ids[entry.parent_namespace_uri],
                local_name_ids[entry.parent_local_name],
                local_name_ids[entry.child_local_name],
            )
            cardinality_by_key.setdefault(key, entry)
        cardinalities = sorted(cardinality_by_key.items())

        versioned_by_record: Dict[Tuple[int, int, int, OfficeVersion, int, int], VersionedParticleEntry] = {}
        for entry in self.metadata.versioned_particles:
            record_key = (
                namespace_ids[entry.parent_namespace_uri],
                local_name_ids[entry.parent_local_name],
                local_name_ids[entry.child_local_name],
                entry.min_version,
                entry.min_occurs,
                entry.max_occurs,
            )
            versioned_by_record.setdefault(record_key, entry)
        versioned_particles = sorted(
            versioned_by_record.items(),
            key=lambda item: (item[0][0], item[0][1], item[0][2], list(OfficeVersion).index(item[0][3])),
        )

        namespace_versions: Dict[int, NamespaceVersionEntry] = {}
        for entry in self.metadata.namespace_versions:
            namespace_versions.setdefault(namespace_ids[entry.namespace_uri], entry)

        def esc(value: str) -> str:
            return value.replace("\\", "\\\\").replace('"', '\\"')

        w.writeln(f"// Namespaces: {len(namespaces)}, local names: {len(local_names)}, values: {len(values)}, "
                  f"cardinality records: {len(cardinalities)}, "
                  f"versioned records: {len(versioned_particles)}")
        w.writeln("using SymbolId = std::uint16_t;")
        w.writeln()
        w.writeln(f"constexpr std::array<std::string_view, {len(namespaces)}> kNamespacePool = {{{{")
        w.indent()
        for value in namespaces:
            w.writeln(f'"{esc(value)}",')
        w.dedent()
        w.writeln("}};")
        w.writeln(f"constexpr std::array<std::string_view, {len(local_names)}> kLocalNamePool = {{{{")
        w.indent()
        for value in local_names:
            w.writeln(f'"{esc(value)}",')
        w.dedent()
        w.writeln("}};")
        w.writeln(f"constexpr std::array<std::string_view, {len(values)}> kValidationValuePool = {{{{")
        w.indent()
        for value in values:
            w.writeln(f'"{esc(value)}",')
        w.dedent()
        w.writeln("}};")
        w.writeln(f"constexpr std::array<std::string_view, {len(document_types)}> kDocumentTypePool = {{{{")
        w.indent()
        for value in document_types:
            w.writeln(f'"{esc(value)}",')
        w.dedent()
        w.writeln("}};")
        w.writeln()
        w.writeln("constexpr SymbolId kNoSymbolId = 0xFFFF;")
        w.writeln("struct CompactElementKey { SymbolId namespace_id; SymbolId local_name_id; };")
        w.writeln("struct CompactContextKey { SymbolId namespace_id; SymbolId local_name_id; SymbolId parent_name_id; };")
        w.writeln("struct CompactFacetKey {")
        w.indent()
        w.writeln("SymbolId namespace_id;")
        w.writeln("SymbolId element_name_id;")
        w.writeln("SymbolId attribute_name_id;")
        w.writeln("SymbolId parent_name_id;")
        w.dedent()
        w.writeln("};")
        w.writeln("struct CompactParticleKey {")
        w.indent()
        w.writeln("SymbolId namespace_id;")
        w.writeln("SymbolId parent_name_id;")
        w.writeln("SymbolId child_name_id;")
        w.dedent()
        w.writeln("};")
        w.writeln("constexpr auto operator==(const CompactParticleKey& left, const CompactParticleKey& right) -> bool {")
        w.indent()
        w.writeln("return left.namespace_id == right.namespace_id && left.parent_name_id == right.parent_name_id &&")
        w.writeln("       left.child_name_id == right.child_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto ParticleKeyLess(const CompactParticleKey& left, const CompactParticleKey& right) -> bool {")
        w.indent()
        w.writeln("if (left.namespace_id != right.namespace_id) return left.namespace_id < right.namespace_id;")
        w.writeln("if (left.parent_name_id != right.parent_name_id) return left.parent_name_id < right.parent_name_id;")
        w.writeln("return left.child_name_id < right.child_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("struct CompactCardinalityRecord { CompactParticleKey key; CardinalitySpec spec; };")
        w.writeln("struct CompactVersionedParticleRecord { CompactParticleKey key; VersionedParticleSpec spec; };")
        w.writeln("struct CompactRequiredAttributeRecord { CompactContextKey key; RequiredAttributeSpec spec; };")
        w.writeln("struct CompactChildOrderRecord { CompactElementKey key; ChildOrderSpec spec; };")
        w.writeln("struct CompactChoiceParticleRecord { CompactElementKey key; ChoiceParticleSpec spec; };")
        w.writeln("struct CompactIdAttributeRecord { CompactElementKey key; IdAttributeSpec spec; };")
        w.writeln("struct CompactAttributeFacetRecord { CompactFacetKey key; AttributeFacetSpec spec; };")
        w.writeln("struct CompactRelationshipRecord {")
        w.indent()
        w.writeln("CompactElementKey key;")
        w.writeln("std::vector<RelationshipAttrCheckSpec> specs;")
        w.dedent()
        w.writeln("};")
        w.writeln("struct CompactRequiredNamespaceRecord {")
        w.indent()
        w.writeln("SymbolId document_type_id;")
        w.writeln("std::vector<std::string_view> namespaces;")
        w.dedent()
        w.writeln("};")
        w.writeln("struct CompactNamespaceVersionRecord {")
        w.indent()
        w.writeln("SymbolId namespace_id;")
        w.writeln("openxml::metadata::OfficeVersion min_version;")
        w.dedent()
        w.writeln("};")
        w.writeln()
        w.writeln("template <std::size_t Size>")
        w.writeln("auto FindSymbolId(const std::array<std::string_view, Size>& pool, std::string_view value)")
        w.writeln("    -> std::optional<SymbolId> {")
        w.indent()
        w.writeln("const auto it = std::lower_bound(pool.begin(), pool.end(), value);")
        w.writeln("if (it == pool.end() || *it != value) return std::nullopt;")
        w.writeln("return static_cast<SymbolId>(it - pool.begin());")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto operator==(const CompactElementKey& left, const CompactElementKey& right) -> bool {")
        w.indent()
        w.writeln("return left.namespace_id == right.namespace_id && left.local_name_id == right.local_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto ElementKeyLess(const CompactElementKey& left, const CompactElementKey& right) -> bool {")
        w.indent()
        w.writeln("if (left.namespace_id != right.namespace_id) return left.namespace_id < right.namespace_id;")
        w.writeln("return left.local_name_id < right.local_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto operator==(const CompactContextKey& left, const CompactContextKey& right) -> bool {")
        w.indent()
        w.writeln("return left.namespace_id == right.namespace_id && left.local_name_id == right.local_name_id &&")
        w.writeln("       left.parent_name_id == right.parent_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto ContextKeyLess(const CompactContextKey& left, const CompactContextKey& right) -> bool {")
        w.indent()
        w.writeln("if (left.namespace_id != right.namespace_id) return left.namespace_id < right.namespace_id;")
        w.writeln("if (left.local_name_id != right.local_name_id) return left.local_name_id < right.local_name_id;")
        w.writeln("return left.parent_name_id < right.parent_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto operator==(const CompactFacetKey& left, const CompactFacetKey& right) -> bool {")
        w.indent()
        w.writeln("return left.namespace_id == right.namespace_id && left.element_name_id == right.element_name_id &&")
        w.writeln("       left.attribute_name_id == right.attribute_name_id && left.parent_name_id == right.parent_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("constexpr auto FacetKeyLess(const CompactFacetKey& left, const CompactFacetKey& right) -> bool {")
        w.indent()
        w.writeln("if (left.namespace_id != right.namespace_id) return left.namespace_id < right.namespace_id;")
        w.writeln("if (left.element_name_id != right.element_name_id) return left.element_name_id < right.element_name_id;")
        w.writeln("if (left.attribute_name_id != right.attribute_name_id) return left.attribute_name_id < right.attribute_name_id;")
        w.writeln("return left.parent_name_id < right.parent_name_id;")
        w.dedent()
        w.writeln("}")
        w.writeln("auto ResolveParticleKey(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                        std::string_view child_name) -> std::optional<CompactParticleKey> {")
        w.indent()
        w.writeln("const auto namespace_id = FindSymbolId(kNamespacePool, parent_ns);")
        w.writeln("const auto parent_name_id = FindSymbolId(kLocalNamePool, parent_name);")
        w.writeln("const auto child_name_id = FindSymbolId(kLocalNamePool, child_name);")
        w.writeln("if (!namespace_id || !parent_name_id || !child_name_id) return std::nullopt;")
        w.writeln("return CompactParticleKey{*namespace_id, *parent_name_id, *child_name_id};")
        w.dedent()
        w.writeln("}")
        w.writeln("auto ResolveElementKey(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> std::optional<CompactElementKey> {")
        w.indent()
        w.writeln("const auto namespace_id = FindSymbolId(kNamespacePool, namespace_uri);")
        w.writeln("const auto local_name_id = FindSymbolId(kLocalNamePool, local_name);")
        w.writeln("if (!namespace_id || !local_name_id) return std::nullopt;")
        w.writeln("return CompactElementKey{*namespace_id, *local_name_id};")
        w.dedent()
        w.writeln("}")
        w.writeln()
        w.writeln(f"constexpr std::array<CompactCardinalityRecord, {len(cardinalities)}> kCardinalityRecords = {{{{")
        w.indent()
        for key, entry in cardinalities:
            w.writeln(f"{{{{{key[0]}, {key[1]}, {key[2]}}}, {{{entry.min_occurs}, {entry.max_occurs}}}}},")
        w.dedent()
        w.writeln("}};")
        w.writeln()
        w.writeln(f"constexpr std::array<CompactVersionedParticleRecord, {len(versioned_particles)}> "
                  "kVersionedParticleRecords = {{")
        w.indent()
        for record_key, entry in versioned_particles:
            w.writeln(
                f"{{{{{record_key[0]}, {record_key[1]}, {record_key[2]}}}, "
                f"{{{entry.min_occurs}, {entry.max_occurs}, "
                f"openxml::metadata::OfficeVersion::{entry.min_version.name}}}}},"
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()
        ordered_namespace_versions = sorted(namespace_versions.items())
        w.writeln(f"constexpr std::array<CompactNamespaceVersionRecord, {len(ordered_namespace_versions)}> "
                  "kNamespaceVersionRecords = {{")
        w.indent()
        for namespace_id, entry in ordered_namespace_versions:
            w.writeln(
                f"{{{namespace_id}, openxml::metadata::OfficeVersion::{entry.min_version.name}}},"
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_id_attributes_table(self, w: CppWriter) -> None:
        """Generate compact ID-attribute records."""
        w.writeln("// =============================================================================")
        w.writeln("// ID Attributes Table")
        w.writeln("// =============================================================================")
        w.writeln()

        _, _, namespace_ids, local_name_ids, value_ids = self._validation_symbol_pools()
        rows: Dict[Tuple[int, int], IdAttributeEntry] = {}
        for entry in self.metadata.id_attributes:
            key = (namespace_ids[entry.namespace_uri], local_name_ids[entry.local_name])
            rows.setdefault(key, entry)

        ordered_rows = sorted(rows.items())
        w.writeln(f"constexpr std::array<CompactIdAttributeRecord, {len(ordered_rows)}> "
                  "kIdAttributeRecords = {{")
        w.indent()
        for key, entry in ordered_rows:
            w.writeln(
                "{{%d, %d}, {kLocalNamePool[%d], kValidationValuePool[%d]}}," % (
                    key[0], key[1], local_name_ids[entry.id_attribute_name], value_ids[entry.id_type]
                )
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_attribute_facets_table(self, w: CppWriter) -> None:
        """D2: generate the attribute value facets lookup table.

        Keyed by "namespace:element:attribute" -> AttributeFacetSpec. Only
        attributes carrying at least one facet are present (see
        extract_attribute_facets)."""
        w.writeln("// =============================================================================")
        w.writeln("// Attribute Value Facets Table (D2: schema-driven value validation)")
        w.writeln("// =============================================================================")
        w.writeln()

        _, _, namespace_ids, local_name_ids, value_ids = self._validation_symbol_pools()
        # Deduplicate by (ns, element, attribute); first occurrence wins —
        # UNLESS the same (element, attribute) has conflicting facet sets from
        # different schema types (w:name: CT_StyleName pattern-only vs
        # CT_FFName MaxLength-20). Conflicts emit one row PER PARENT local
        # name (key ns:element:attr\0parent); the runtime resolves by the
        # element's actual parent (S5).
        groups: Dict[Tuple[str, str, str], List[AttributeFacetEntry]] = {}
        for entry in self.metadata.attribute_facets:
            key = (entry.namespace_uri, entry.element_local_name, entry.attribute_local_name)
            groups.setdefault(key, []).append(entry)

        rows: Dict[Tuple[str, str, str, Optional[str]], AttributeFacetEntry] = {}
        for key in sorted(groups.keys()):
            group = groups[key]
            # Distinct facet signatures?
            sigs = {
                (e.pattern, e.min_length, e.max_length, e.is_non_negative)
                for e in group
            }
            if len(sigs) == 1:
                rows[(key[0], key[1], key[2], None)] = group[0]
                continue
            # Conflicting contexts: per-parent rows; parentless entries keep
            # the plain key.
            for e in group:
                if not e.parent_local_names:
                    rows.setdefault((key[0], key[1], key[2], None), e)
                    continue
                for p in sorted(e.parent_local_names):
                    rows[(key[0], key[1], key[2], p)] = e

        ordered_rows = sorted(
            rows.items(),
            key=lambda item: (
                namespace_ids[item[0][0]],
                local_name_ids[item[0][1]],
                local_name_ids[item[0][2]],
                local_name_ids[item[0][3]] if item[0][3] is not None else 0xFFFF,
            ),
        )
        w.writeln(f"constexpr std::array<CompactAttributeFacetRecord, {len(ordered_rows)}> "
                  "kAttributeFacetRecords = {{")
        w.indent()
        for (namespace_uri, element_name, attribute_name, parent_name), entry in ordered_rows:
            min_len = entry.min_length if entry.min_length is not None else -1
            max_len = entry.max_length if entry.max_length is not None else -1
            non_neg = "true" if entry.is_non_negative else "false"
            parent_id = local_name_ids[parent_name] if parent_name is not None else 0xFFFF
            w.writeln(
                "{{%d, %d, %d, %d}, {kLocalNamePool[%d], kValidationValuePool[%d], %d, %d, %s}}," % (
                    namespace_ids[namespace_uri], local_name_ids[element_name],
                    local_name_ids[attribute_name], parent_id, local_name_ids[entry.attribute_local_name],
                    value_ids[entry.pattern], min_len, max_len, non_neg,
                )
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_relationship_attr_checks_table(self, w: CppWriter) -> None:
        """D1: generate the relationship-type schematron checks table.

        Keyed by "namespace:element" -> vector of {attribute_local, type_uri}.
        Multiple checks per element are preserved (e.g. v:imagedata -> 4 image
        refs). (attribute, type) pairs are deduplicated within an element.
        """
        w.writeln("// =============================================================================")
        w.writeln("// Relationship-Type Schematron Checks Table (D1)")
        w.writeln("// =============================================================================")
        w.writeln()

        # Group by element key, dedup (attr, type) pairs.
        by_key: Dict[Tuple[str, str], List[Tuple[str, str]]] = {}
        for entry in self.metadata.relationship_attr_checks:
            key = (entry.namespace_uri, entry.element_local_name)
            pair = (entry.attribute_local_name, entry.relationship_type_uri)
            lst = by_key.setdefault(key, [])
            if pair not in lst:
                lst.append(pair)

        _, _, namespace_ids, local_name_ids, value_ids = self._validation_symbol_pools()
        ordered_rows = sorted(
            by_key.items(),
            key=lambda item: (
                namespace_ids[item[0][0]],
                local_name_ids[item[0][1]],
            ),
        )
        w.writeln(f"const std::array<CompactRelationshipRecord, {len(ordered_rows)}> "
                  "kRelationshipRecords = {{")
        w.indent()
        for (namespace_uri, element_name), pairs in ordered_rows:
            items = ", ".join(
                "{kLocalNamePool[%d], kValidationValuePool[%d]}" % (
                    local_name_ids[attribute_name], value_ids[type_uri]
                )
                for attribute_name, type_uri in pairs
            )
            w.writeln(
                "{{%d, %d}, {%s}}," % (
                    namespace_ids[namespace_uri], local_name_ids[element_name], items
                )
            )
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_required_namespaces_table(self, w: CppWriter) -> None:
        """Generate compact required-namespace records."""
        w.writeln("// =============================================================================")
        w.writeln("// Required Namespaces Table")
        w.writeln("// =============================================================================")
        w.writeln()

        namespace_pool, _, namespace_ids, _, _ = self._validation_symbol_pools()
        document_types = sorted({entry.document_type for entry in self.metadata.required_namespaces})
        document_type_ids = {value: index for index, value in enumerate(document_types)}
        rows: Dict[int, RequiredNamespaceEntry] = {}
        for entry in self.metadata.required_namespaces:
            rows.setdefault(document_type_ids[entry.document_type], entry)

        ordered_rows = sorted(rows.items())
        w.writeln(f"const std::array<CompactRequiredNamespaceRecord, {len(ordered_rows)}> "
                  "kRequiredNamespaceRecords = {{")
        w.indent()
        for document_type_id, entry in ordered_rows:
            namespaces = ", ".join(
                f"kNamespacePool[{namespace_ids[namespace_uri]}]"
                for namespace_uri in entry.required_namespaces
            )
            w.writeln("{%d, {%s}}," % (document_type_id, namespaces))
        w.dedent()
        w.writeln("}};")
        w.writeln()

    def _generate_lookup_functions(self, w: CppWriter) -> None:
        """Generate lookup function implementations."""
        w.writeln("// =============================================================================")
        w.writeln("// Lookup Function Implementations")
        w.writeln("// =============================================================================")
        w.writeln()

        # GetRequiredAttributes
        w.writeln("OPENXML_API auto GetRequiredAttributes(std::string_view namespace_uri,")
        w.writeln("                                         std::string_view local_name,")
        w.writeln("                                         std::string_view parent_local_name)")
        w.writeln("    -> const RequiredAttributeSpec* {")
        w.indent()
        # S2: context-sensitive lookup. When the caller supplies a parent local
        # name, try the parent-scoped key first (ns:local\\0parent); fall back
        # to the plain key when no parent-scoped row exists.
        w.writeln("const auto element_key = ResolveElementKey(namespace_uri, local_name);")
        w.writeln("if (!element_key) return nullptr;")
        w.writeln("if (!parent_local_name.empty()) {")
        w.indent()
        w.writeln("const auto parent_id = FindSymbolId(kLocalNamePool, parent_local_name);")
        w.writeln("if (parent_id) {")
        w.indent()
        w.writeln("const CompactContextKey key{element_key->namespace_id, element_key->local_name_id, *parent_id};")
        w.writeln("const auto it = std::lower_bound(kRequiredAttributeRecords.begin(), kRequiredAttributeRecords.end(), key,")
        w.writeln("    [](const CompactRequiredAttributeRecord& record, const CompactContextKey& value) {")
        w.writeln("        return ContextKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it != kRequiredAttributeRecords.end() && it->key == key) return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.dedent()
        w.writeln("}")
        w.writeln("const CompactContextKey key{element_key->namespace_id, element_key->local_name_id, kNoSymbolId};")
        w.writeln("const auto it = std::lower_bound(kRequiredAttributeRecords.begin(), kRequiredAttributeRecords.end(), key,")
        w.writeln("    [](const CompactRequiredAttributeRecord& record, const CompactContextKey& value) {")
        w.writeln("        return ContextKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kRequiredAttributeRecords.end() || !(it->key == key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        w.writeln("OPENXML_API auto GetVersionedParticle(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name, openxml::metadata::OfficeVersion target_version)")
        w.writeln("                    -> const VersionedParticleSpec* {")
        w.indent()
        w.writeln("const auto key = ResolveParticleKey(parent_ns, parent_name, child_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("auto it = std::lower_bound(kVersionedParticleRecords.begin(), kVersionedParticleRecords.end(), *key,")
        w.writeln("    [](const CompactVersionedParticleRecord& record, const CompactParticleKey& value) {")
        w.writeln("        return ParticleKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kVersionedParticleRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("const VersionedParticleSpec* selected = nullptr;")
        w.writeln("for (; it != kVersionedParticleRecords.end() && it->key == *key; ++it) {")
        w.indent()
        w.writeln("if (static_cast<unsigned>(it->spec.min_version) <= static_cast<unsigned>(target_version)) selected = &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln("return selected;")
        w.dedent()
        w.writeln("}")
        w.writeln()
        w.writeln("OPENXML_API auto GetParticleMinimumVersion(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name) -> std::optional<openxml::metadata::OfficeVersion> {")
        w.indent()
        w.writeln("const auto key = ResolveParticleKey(parent_ns, parent_name, child_name);")
        w.writeln("if (!key) return std::nullopt;")
        w.writeln("auto it = std::lower_bound(kVersionedParticleRecords.begin(), kVersionedParticleRecords.end(), *key,")
        w.writeln("    [](const CompactVersionedParticleRecord& record, const CompactParticleKey& value) {")
        w.writeln("        return ParticleKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kVersionedParticleRecords.end() || !(it->key == *key)) return std::nullopt;")
        w.writeln("return it->spec.min_version;")
        w.dedent()
        w.writeln("}")
        w.writeln()
        w.writeln("OPENXML_API auto GetNamespaceVersion(std::string_view namespace_uri)")
        w.writeln("                    -> std::optional<openxml::metadata::OfficeVersion> {")
        w.indent()
        w.writeln("const auto namespace_id = FindSymbolId(kNamespacePool, namespace_uri);")
        w.writeln("if (!namespace_id) return std::nullopt;")
        w.writeln("auto it = std::lower_bound(kNamespaceVersionRecords.begin(), kNamespaceVersionRecords.end(), *namespace_id,")
        w.writeln("    [](const CompactNamespaceVersionRecord& record, SymbolId value) {")
        w.writeln("        return record.namespace_id < value;")
        w.writeln("    });")
        w.writeln("if (it == kNamespaceVersionRecords.end() || it->namespace_id != *namespace_id) return std::nullopt;")
        w.writeln("return it->min_version;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # GetChildOrder
        w.writeln("OPENXML_API auto GetChildOrder(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const ChildOrderSpec* {")
        w.indent()
        w.writeln("const auto key = ResolveElementKey(namespace_uri, local_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kChildOrderRecords.begin(), kChildOrderRecords.end(), *key,")
        w.writeln("    [](const CompactChildOrderRecord& record, const CompactElementKey& value) {")
        w.writeln("        return ElementKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kChildOrderRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # GetChoiceParticles
        w.writeln("OPENXML_API auto GetChoiceParticles(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const ChoiceParticleSpec* {")
        w.indent()
        w.writeln("const auto key = ResolveElementKey(namespace_uri, local_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kChoiceParticleRecords.begin(), kChoiceParticleRecords.end(), *key,")
        w.writeln("    [](const CompactChoiceParticleRecord& record, const CompactElementKey& value) {")
        w.writeln("        return ElementKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kChoiceParticleRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # GetCardinality
        w.writeln("OPENXML_API auto GetCardinality(std::string_view parent_ns, std::string_view parent_name,")
        w.writeln("                    std::string_view child_name) -> const CardinalitySpec* {")
        w.indent()
        w.writeln("const auto key = ResolveParticleKey(parent_ns, parent_name, child_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kCardinalityRecords.begin(), kCardinalityRecords.end(), *key,")
        w.writeln("    [](const CompactCardinalityRecord& record, const CompactParticleKey& value) {")
        w.writeln("        return ParticleKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kCardinalityRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # GetIdAttribute
        w.writeln("OPENXML_API auto GetIdAttribute(std::string_view namespace_uri, std::string_view local_name)")
        w.writeln("    -> const IdAttributeSpec* {")
        w.indent()
        w.writeln("const auto key = ResolveElementKey(namespace_uri, local_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kIdAttributeRecords.begin(), kIdAttributeRecords.end(), *key,")
        w.writeln("    [](const CompactIdAttributeRecord& record, const CompactElementKey& value) {")
        w.writeln("        return ElementKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kIdAttributeRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # D2: GetAttributeFacets (S5: parent-aware for same-named elements)
        w.writeln("OPENXML_API auto GetAttributeFacets(std::string_view namespace_uri, std::string_view element_name,")
        w.writeln("                        std::string_view attribute_name, std::string_view parent_local_name)")
        w.writeln("                        -> const AttributeFacetSpec* {")
        w.indent()
        w.writeln("const auto element_key = ResolveElementKey(namespace_uri, element_name);")
        w.writeln("const auto attribute_id = FindSymbolId(kLocalNamePool, attribute_name);")
        w.writeln("if (!element_key || !attribute_id) return nullptr;")
        w.writeln("if (!parent_local_name.empty()) {")
        w.indent()
        w.writeln("const auto parent_id = FindSymbolId(kLocalNamePool, parent_local_name);")
        w.writeln("if (parent_id) {")
        w.indent()
        w.writeln("const CompactFacetKey key{element_key->namespace_id, element_key->local_name_id, *attribute_id, *parent_id};")
        w.writeln("const auto it = std::lower_bound(kAttributeFacetRecords.begin(), kAttributeFacetRecords.end(), key,")
        w.writeln("    [](const CompactAttributeFacetRecord& record, const CompactFacetKey& value) {")
        w.writeln("        return FacetKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it != kAttributeFacetRecords.end() && it->key == key) return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.dedent()
        w.writeln("}")
        w.writeln("const CompactFacetKey key{element_key->namespace_id, element_key->local_name_id, *attribute_id, kNoSymbolId};")
        w.writeln("const auto it = std::lower_bound(kAttributeFacetRecords.begin(), kAttributeFacetRecords.end(), key,")
        w.writeln("    [](const CompactAttributeFacetRecord& record, const CompactFacetKey& value) {")
        w.writeln("        return FacetKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kAttributeFacetRecords.end() || !(it->key == key)) return nullptr;")
        w.writeln("return &it->spec;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # D1: GetRelationshipAttrChecks
        w.writeln("OPENXML_API auto GetRelationshipAttrChecks(std::string_view namespace_uri, std::string_view element_name)")
        w.writeln("    -> const std::vector<RelationshipAttrCheckSpec>* {")
        w.indent()
        w.writeln("const auto key = ResolveElementKey(namespace_uri, element_name);")
        w.writeln("if (!key) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kRelationshipRecords.begin(), kRelationshipRecords.end(), *key,")
        w.writeln("    [](const CompactRelationshipRecord& record, const CompactElementKey& value) {")
        w.writeln("        return ElementKeyLess(record.key, value);")
        w.writeln("    });")
        w.writeln("if (it == kRelationshipRecords.end() || !(it->key == *key)) return nullptr;")
        w.writeln("return &it->specs;")
        w.dedent()
        w.writeln("}")
        w.writeln()

        # GetRequiredNamespaces
        w.writeln("OPENXML_API auto GetRequiredNamespaces(std::string_view document_type)")
        w.writeln("    -> const std::vector<std::string_view>* {")
        w.indent()
        w.writeln("const auto document_type_id = FindSymbolId(kDocumentTypePool, document_type);")
        w.writeln("if (!document_type_id) return nullptr;")
        w.writeln("const auto it = std::lower_bound(kRequiredNamespaceRecords.begin(), kRequiredNamespaceRecords.end(),")
        w.writeln("                                 *document_type_id,")
        w.writeln("    [](const CompactRequiredNamespaceRecord& record, SymbolId value) {")
        w.writeln("        return record.document_type_id < value;")
        w.writeln("    });")
        w.writeln("if (it == kRequiredNamespaceRecords.end() || it->document_type_id != *document_type_id) return nullptr;")
        w.writeln("return &it->namespaces;")
        w.dedent()
        w.writeln("}")
        w.writeln()

    def _shorten_namespace(self, ns_uri: str) -> str:
        """Shorten namespace URI for comments."""
        # Common prefixes to shorten
        prefixes = [
            ("http://schemas.openxmlformats.org/", "oxml:"),
            ("http://schemas.microsoft.com/office/", "ms-office:"),
            ("http://schemas.microsoft.com/", "ms:"),
        ]
        for prefix, short in prefixes:
            if ns_uri.startswith(prefix):
                return short + ns_uri[len(prefix):]
        return ns_uri
