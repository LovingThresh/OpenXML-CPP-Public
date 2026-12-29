"""
Core data models for OpenXML code generation.

This module defines the complete data model hierarchy mirroring the Open-XML-SDK
generator architecture. These models represent the OpenXML schema types, parts,
namespaces, and related metadata.

Design Principles:
1. Immutable where possible - use dataclasses with frozen=False for mutability where needed
2. Type-safe - use proper type hints and Optional/List types
3. Complete - model all aspects of the OpenXML schema
4. Clean separation - each model represents one concept
"""

from dataclasses import dataclass, field
from typing import List, Optional, Dict, Any
from enum import Enum, auto


# =============================================================================
# Enumerations
# =============================================================================

class OfficeVersion(Enum):
    """Office version for feature availability."""
    Office2007 = "Office2007"
    Office2010 = "Office2010"
    Office2013 = "Office2013"
    Office2016 = "Office2016"
    Office2019 = "Office2019"
    Office2021 = "Office2021"
    Microsoft365 = "Microsoft365"

    @classmethod
    def from_string(cls, value: Optional[str]) -> "OfficeVersion":
        """Convert string to OfficeVersion, defaults to Office2007."""
        if not value:
            return cls.Office2007
        try:
            return cls(value)
        except ValueError:
            return cls.Office2007

    def __lt__(self, other: "OfficeVersion") -> bool:
        order = list(OfficeVersion)
        return order.index(self) < order.index(other)

    def __le__(self, other: "OfficeVersion") -> bool:
        return self == other or self < other


class ParticleType(Enum):
    """Type of particle in schema composition."""
    Element = "Element"
    Sequence = "Sequence"
    Choice = "Choice"
    All = "All"
    Group = "Group"
    Any = "Any"


class ParticleOrderType(Enum):
    """Composite type ordering for children."""
    Sequence = "Sequence"
    Choice = "Choice"
    All = "All"
    Other = "Other"


class ArgumentType(Enum):
    """Type of validator argument."""
    Long = "Long"
    String = "String"
    Version = "Version"
    Boolean = "Boolean"
    Double = "Double"
    Type = "Type"


# =============================================================================
# QName and TypedQName - Core XML naming
# =============================================================================

@dataclass
class QName:
    """
    Qualified name with namespace prefix and local name.

    Examples:
        QName("w", "document") -> "w:document"
        QName("", "val") -> "val"
    """
    prefix: str = ""
    name: str = ""

    @classmethod
    def parse(cls, value: str) -> "QName":
        """Parse a string like 'w:document' into QName."""
        if not value:
            return cls()
        if ':' in value:
            parts = value.split(':', 1)
            return cls(prefix=parts[0], name=parts[1])
        return cls(prefix="", name=value)

    @property
    def is_empty(self) -> bool:
        return not self.name

    def __str__(self) -> str:
        if not self.prefix:
            return self.name
        return f"{self.prefix}:{self.name}"

    def __hash__(self) -> int:
        return hash((self.prefix, self.name))

    def __eq__(self, other: object) -> bool:
        if isinstance(other, QName):
            return self.prefix == other.prefix and self.name == other.name
        return False


@dataclass
class TypedQName:
    """
    Typed qualified name combining type QName and element QName.

    Format: "type_prefix:type_name/elem_prefix:elem_name"
    Example: "w:CT_Document/w:document"
    """
    type: QName = field(default_factory=QName)
    qname: QName = field(default_factory=QName)

    @classmethod
    def parse(cls, value: str) -> "TypedQName":
        """Parse a string like 'w:CT_Document/w:document' into TypedQName."""
        if not value:
            return cls()
        if '/' in value:
            parts = value.split('/', 1)
            return cls(
                type=QName.parse(parts[0]),
                qname=QName.parse(parts[1])
            )
        # If no '/', treat as type only
        return cls(type=QName.parse(value), qname=QName())

    def __str__(self) -> str:
        return f"{self.type}/{self.qname}"

    def __hash__(self) -> int:
        return hash((self.type, self.qname))

    def __eq__(self, other: object) -> bool:
        if isinstance(other, TypedQName):
            return self.type == other.type and self.qname == other.qname
        return False


# =============================================================================
# Namespace Information
# =============================================================================

@dataclass
class NamespaceInfo:
    """
    Namespace mapping information.

    Maps XML namespace prefix to URI and C++ namespace.
    """
    prefix: str = ""
    uri: str = ""
    cpp_namespace: str = ""
    version: OfficeVersion = OfficeVersion.Office2007

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "NamespaceInfo":
        """Create from JSON dictionary."""
        return cls(
            prefix=data.get("Prefix", ""),
            uri=data.get("Uri", ""),
            cpp_namespace=data.get("CppNamespace", ""),
            version=OfficeVersion.from_string(data.get("Version"))
        )


# =============================================================================
# Validator and Argument
# =============================================================================

@dataclass
class Argument:
    """Validator argument with type and value."""
    type: ArgumentType = ArgumentType.String
    name: str = ""
    value: str = ""

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "Argument":
        """Create from JSON dictionary."""
        type_str = data.get("Type", "String")
        try:
            arg_type = ArgumentType(type_str)
        except ValueError:
            arg_type = ArgumentType.String
        return cls(
            type=arg_type,
            name=data.get("Name", ""),
            value=str(data.get("Value", ""))
        )


@dataclass
class Validator:
    """Schema validator specification."""
    name: str = ""
    type: Optional[str] = None
    is_list: bool = False
    union_id: Optional[int] = None
    is_initial_version: bool = False
    arguments: List[Argument] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "Validator":
        """Create from JSON dictionary."""
        return cls(
            name=data.get("Name", ""),
            type=data.get("Type"),
            is_list=data.get("IsList", False),
            union_id=data.get("UnionId"),
            is_initial_version=data.get("IsInitialVersion", False),
            arguments=[Argument.from_dict(a) for a in data.get("Arguments", [])]
        )


# =============================================================================
# Schema Attribute
# =============================================================================

@dataclass
class SchemaAttribute:
    """
    XML attribute definition in a schema type.

    Represents an attribute that can appear on an element,
    with its type, property name, and validators.
    """
    qname: QName = field(default_factory=QName)
    property_name: str = ""
    type: str = ""  # e.g., "StringValue", "EnumValue<...>"
    version: OfficeVersion = OfficeVersion.Office2007
    property_comments: str = ""
    validators: List[Validator] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaAttribute":
        """Create from JSON dictionary."""
        qname = QName.parse(data.get("QName", ""))
        prop_name = data.get("PropertyName", "")
        if not prop_name and qname.name:
            # Auto-derive property name from QName
            prop_name = qname.name[0].upper() + qname.name[1:] if qname.name else ""

        return cls(
            qname=qname,
            property_name=prop_name,
            type=data.get("Type", "StringValue"),
            version=OfficeVersion.from_string(data.get("Version")),
            property_comments=data.get("PropertyComments", prop_name),
            validators=[Validator.from_dict(v) for v in data.get("Validators", [])]
        )


# =============================================================================
# Schema Element (Child element reference)
# =============================================================================

@dataclass
class SchemaElement:
    """
    Child element reference in a schema type.

    Represents a possible child element that can appear
    within a parent element type.
    """
    name: TypedQName = field(default_factory=TypedQName)
    property_name: str = ""
    property_comments: str = ""

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaElement":
        """Create from JSON dictionary."""
        return cls(
            name=TypedQName.parse(data.get("Name", "")),
            property_name=data.get("PropertyName", ""),
            property_comments=data.get("PropertyComments", data.get("PropertyName", ""))
        )


# =============================================================================
# Particle - Schema composition
# =============================================================================

@dataclass
class ParticleVersion:
    """Occurrence constraints for a specific version."""
    min: int = 0
    max: int = 0  # 0 means unbounded (C# SDK convention: MaxOccurs == 0 => UnboundedMaxOccurs)
    version: OfficeVersion = OfficeVersion.Office2007

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "ParticleVersion":
        """Create from JSON dictionary.

        The schema JSON uses `Occurs: [{}]` (empty object) to mean "unbounded"
        — the C# generator writes ElementParticle(type, min, max) with
        max=0 for that shape, and ParticleConstraint.UnboundedMaxOccurs is
        `MaxOccurs == 0`. A MISSING "Max" key therefore means unbounded (0),
        NOT 1: defaulting to 1 made every unbounded element (1177 entries,
        e.g. w:style inside w:styles) validate as max-occurs-1 and produced
        false Sch_TooManyElements errors on engine-authored documents.
        """
        return cls(
            # ParticleVersion's CLR fields default to zero. This differs from
            # a missing Occurs property, whose Particle initializer is 1..1.
            min=data.get("Min", 0),
            max=data.get("Max", 0),
            version=OfficeVersion.from_string(data.get("Version"))
        )


@dataclass
class Particle:
    """
    Schema particle representing composition structure.

    Particles define how child elements can be combined:
    - Element: A single element reference
    - Sequence: Elements must appear in order
    - Choice: Only one of the elements can appear
    - All: All elements must appear (any order)
    """
    name: TypedQName = field(default_factory=TypedQName)
    kind: ParticleType = ParticleType.Element
    namespace: str = ""
    require_filter: bool = False
    initial_version: OfficeVersion = OfficeVersion.Office2007
    occurs: List[ParticleVersion] = field(default_factory=list)
    items: List["Particle"] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "Particle":
        """Create from JSON dictionary."""
        kind_str = data.get("Kind", "Element")
        try:
            kind = ParticleType(kind_str)
        except ValueError:
            kind = ParticleType.Element

        occurs = data.get("Occurs", [{"Min": 1, "Max": 1}])
        if isinstance(occurs, list):
            occurs_list = [ParticleVersion.from_dict(o) for o in occurs]
        else:
            occurs_list = [ParticleVersion(min=1, max=1)]

        return cls(
            name=TypedQName.parse(data.get("Name", "")),
            kind=kind,
            namespace=data.get("Namespace", ""),
            require_filter=data.get("RequireFilter", False),
            initial_version=OfficeVersion.from_string(data.get("InitialVersion")),
            occurs=occurs_list,
            items=[Particle.from_dict(item) for item in data.get("Items", [])]
        )

    def get_all_elements(self) -> List["Particle"]:
        """Recursively get all element particles."""
        result = []
        if self.kind == ParticleType.Element:
            result.append(self)
        for item in self.items:
            result.extend(item.get_all_elements())
        return result


# =============================================================================
# Schema Enum
# =============================================================================

@dataclass
class SchemaEnumFacet:
    """Enum facet (value) definition."""
    name: str = ""
    value: str = ""
    comments: str = ""
    version: OfficeVersion = OfficeVersion.Office2007

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaEnumFacet":
        """Create from JSON dictionary."""
        name = data.get("Name", "")
        value = data.get("Value", "")
        # Derive name from value if not provided
        if not name and value:
            # Convert value to PascalCase (e.g., "on" -> "On", "darkBlue" -> "DarkBlue")
            name = value[0].upper() + value[1:] if value else ""
        return cls(
            name=name,
            value=value,
            comments=data.get("Comments", ""),
            version=OfficeVersion.from_string(data.get("Version"))
        )


@dataclass
class SchemaEnum:
    """
    Enumeration type definition.

    Represents a set of allowed string values for an attribute or element.
    """
    type: QName = field(default_factory=QName)
    name: str = ""
    summary: str = ""
    version: OfficeVersion = OfficeVersion.Office2007
    facets: List[SchemaEnumFacet] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaEnum":
        """Create from JSON dictionary."""
        name = data.get("Name", "")
        return cls(
            type=QName.parse(data.get("Type", "")),
            name=name,
            summary=data.get("Summary", f"Defines the {name} enumeration."),
            version=OfficeVersion.from_string(data.get("Version")),
            facets=[SchemaEnumFacet.from_dict(f) for f in data.get("Facets", [])]
        )


# =============================================================================
# Schema Type - Main element definition
# =============================================================================

@dataclass
class SchemaType:
    """
    Complete schema type definition.

    Represents an XML element type with all its metadata:
    - Name and class name
    - Base class and inheritance
    - Attributes and children
    - Particle (composition structure)
    - Version requirements
    """
    name: TypedQName = field(default_factory=TypedQName)
    class_name: str = ""
    summary: str = ""
    part: str = ""  # Associated part name if root element
    composite_type: ParticleOrderType = ParticleOrderType.Other
    base_class: str = ""
    is_abstract: bool = False
    is_derived: bool = False
    is_leaf_text: bool = False
    is_leaf_element: bool = False
    version: OfficeVersion = OfficeVersion.Office2007
    attributes: List[SchemaAttribute] = field(default_factory=list)
    children: List[SchemaElement] = field(default_factory=list)
    additional_elements: List[TypedQName] = field(default_factory=list)
    validators: List[Validator] = field(default_factory=list)
    particle: Optional[Particle] = None

    @property
    def is_part(self) -> bool:
        """Check if this type is a part root element."""
        return bool(self.part)

    @property
    def is_root_element(self) -> bool:
        """Check if this is a root element."""
        return self.is_part or self.base_class in ("OpenXmlPartRootElement",)

    @property
    def is_leaf(self) -> bool:
        """Check if this is a leaf element (no children)."""
        return self.is_leaf_element or self.is_leaf_text

    def get_all_known_children(self) -> List[TypedQName]:
        """Get all known child element types."""
        result = []
        if self.particle:
            for elem in self.particle.get_all_elements():
                if elem.name not in result:
                    result.append(elem.name)
        for additional in self.additional_elements:
            if additional not in result:
                result.append(additional)
        return result

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaType":
        """Create from JSON dictionary."""
        composite_str = data.get("CompositeType", "Other")
        try:
            composite = ParticleOrderType(composite_str)
        except ValueError:
            composite = ParticleOrderType.Other

        particle_data = data.get("Particle")
        particle = Particle.from_dict(particle_data) if particle_data else None

        return cls(
            name=TypedQName.parse(data.get("Name", "")),
            class_name=data.get("ClassName", ""),
            summary=data.get("Summary", ""),
            part=data.get("Part", ""),
            composite_type=composite,
            base_class=data.get("BaseClass", "OpenXmlElement"),
            is_abstract=data.get("IsAbstract", False),
            is_derived=data.get("IsDerived", False),
            is_leaf_text=data.get("IsLeafText", False),
            is_leaf_element=data.get("IsLeafElement", False),
            version=OfficeVersion.from_string(data.get("Version")),
            attributes=[SchemaAttribute.from_dict(a) for a in data.get("Attributes", [])],
            children=[SchemaElement.from_dict(c) for c in data.get("Children", [])],
            additional_elements=[TypedQName.parse(e) for e in data.get("AdditionalElements", [])],
            validators=[Validator.from_dict(v) for v in data.get("Validators", [])],
            particle=particle
        )


# =============================================================================
# Schema Namespace - Container for types and enums
# =============================================================================

@dataclass
class SchemaNamespace:
    """
    Schema namespace containing types and enums.

    Represents all types and enumerations defined within
    a single XML namespace.
    """
    target_namespace: str = ""
    types: List[SchemaType] = field(default_factory=list)
    enums: List[SchemaEnum] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "SchemaNamespace":
        """Create from JSON dictionary."""
        return cls(
            target_namespace=data.get("TargetNamespace", ""),
            types=[SchemaType.from_dict(t) for t in data.get("Types", [])],
            enums=[SchemaEnum.from_dict(e) for e in data.get("Enums", [])]
        )


# =============================================================================
# Part Models
# =============================================================================

@dataclass
class PartPaths:
    """Path specifications for different Office applications."""
    general: str = "."
    word: Optional[str] = None
    excel: Optional[str] = None
    powerpoint: Optional[str] = None

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "PartPaths":
        """Create from JSON dictionary."""
        return cls(
            general=data.get("General", "."),
            word=data.get("Word"),
            excel=data.get("Excel"),
            powerpoint=data.get("PowerPoint")
        )


@dataclass
class PartChild:
    """Child part reference in a part definition."""
    name: str = ""
    api_name: str = ""
    min_occurs_is_non_zero: bool = False
    max_occurs_greater_than_one: bool = False
    is_data_part_reference: bool = False
    has_fixed_content: bool = False
    is_special_embedded_part: bool = False

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "PartChild":
        """Create from JSON dictionary."""
        return cls(
            name=data.get("Name", ""),
            api_name=data.get("ApiName", ""),
            min_occurs_is_non_zero=data.get("MinOccursIsNonZero", False),
            max_occurs_greater_than_one=data.get("MaxOccursGreatThanOne", False),
            is_data_part_reference=data.get("IsDataPartReference", False),
            has_fixed_content=data.get("HasFixedContent", False),
            is_special_embedded_part=data.get("IsSpecialEmbeddedPart", False)
        )


@dataclass
class Part:
    """
    Part definition for OpenXML package structure.

    Represents a part (file) within an OpenXML package,
    with its relationships and content type.
    """
    name: str = ""
    base: str = "OpenXmlPart"
    content_type: Optional[str] = None
    relationship_type: str = ""
    target: str = ""
    version: OfficeVersion = OfficeVersion.Office2007
    root: Optional[QName] = None
    root_element: str = ""
    extension: Optional[str] = None
    paths: PartPaths = field(default_factory=PartPaths)
    children: List[PartChild] = field(default_factory=list)

    @property
    def is_package(self) -> bool:
        """Check if this is a package (not a regular part)."""
        return self.base == "OpenXmlPackage"

    @property
    def has_fixed_content(self) -> bool:
        """Check if this part has fixed content type."""
        return self.content_type is not None

    def get_part_constraints(self) -> List[PartChild]:
        """Get child parts that are not data part references."""
        return [c for c in self.children if not c.is_data_part_reference]

    def get_data_part_constraints(self) -> List[PartChild]:
        """Get child parts that are data part references."""
        return [c for c in self.children if c.is_data_part_reference]

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "Part":
        """Create from JSON dictionary."""
        root_str = data.get("Root")
        root = QName.parse(root_str) if root_str else None

        paths_data = data.get("Paths", {})
        paths = PartPaths.from_dict(paths_data) if paths_data else PartPaths()

        return cls(
            name=data.get("Name", ""),
            base=data.get("Base", "OpenXmlPart"),
            content_type=data.get("ContentType"),
            relationship_type=data.get("RelationshipType", ""),
            target=data.get("Target", ""),
            version=OfficeVersion.from_string(data.get("Version")),
            root=root,
            root_element=data.get("RootElement", ""),
            extension=data.get("Extension"),
            paths=paths,
            children=[PartChild.from_dict(c) for c in data.get("Children", [])]
        )


# =============================================================================
# Strongly Typed Element Reference
# =============================================================================

@dataclass
class StronglyTypedElement:
    """Strongly typed element mapping from typed/*.json."""
    name: TypedQName = field(default_factory=TypedQName)
    class_name: str = ""

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "StronglyTypedElement":
        """Create from JSON dictionary."""
        return cls(
            name=TypedQName.parse(data.get("Name", "")),
            class_name=data.get("ClassName", "")
        )


@dataclass
class StronglyTypedNamespace:
    """Collection of strongly typed elements for a namespace."""
    namespace_uri: str = ""
    elements: List[StronglyTypedElement] = field(default_factory=list)

    @classmethod
    def from_list(cls, namespace_uri: str, data: List[Dict[str, Any]]) -> "StronglyTypedNamespace":
        """Create from JSON list."""
        return cls(
            namespace_uri=namespace_uri,
            elements=[StronglyTypedElement.from_dict(e) for e in data]
        )
