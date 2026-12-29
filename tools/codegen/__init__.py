"""
OpenXML Code Generator

A complete code generation system for OpenXML C++ library, generating:
- Element classes from schema definitions
- Part classes from part definitions
- Enum classes from enumeration definitions
- CMake build files

Usage:
    python -m codegen --data-dir ./data --output-dir ./generated

The generator reads JSON data files and produces C++ code in:
- generated/gen_include/ - Header files
- generated/gen_src/ - Source files
"""

from .models import (
    QName, TypedQName, NamespaceInfo,
    SchemaType, SchemaNamespace, SchemaAttribute, SchemaElement,
    SchemaEnum, SchemaEnumFacet,
    Part, PartChild, PartPaths,
    Particle, ParticleType, ParticleOrderType,
    OfficeVersion, ArgumentType,
    Validator, Argument,
    StronglyTypedElement, StronglyTypedNamespace,
)

from .loaders import DataLoader, GeneratorContext
from .cpp_writer import CppWriter
from .element_generator import ElementGenerator
from .part_generator import PartGenerator
from .enum_generator import EnumGenerator
from .cmake_generator import CMakeGenerator
from .validation_generator import ValidationGenerator

__all__ = [
    # Models
    "QName", "TypedQName", "NamespaceInfo",
    "SchemaType", "SchemaNamespace", "SchemaAttribute", "SchemaElement",
    "SchemaEnum", "SchemaEnumFacet",
    "Part", "PartChild", "PartPaths",
    "Particle", "ParticleType", "ParticleOrderType",
    "OfficeVersion", "ArgumentType",
    "Validator", "Argument",
    "StronglyTypedElement", "StronglyTypedNamespace",
    # Loaders
    "DataLoader", "GeneratorContext",
    # Writers
    "CppWriter",
    # Generators
    "ElementGenerator", "PartGenerator", "EnumGenerator",
    "CMakeGenerator", "ValidationGenerator",
]

__version__ = "2.0.0"
