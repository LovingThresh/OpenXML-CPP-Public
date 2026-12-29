"""Identifier sanitization for the code generator (E3).

Generated element accessors are ``Get{Prop}()`` / ``Set{Prop}()``. A handful of
property names shadow handwritten base-class methods -- e.g. property
``Attribute`` produces ``GetAttribute()``/``SetAttribute()`` which clash with
``OpenXmlElement::GetAttribute(std::string_view)`` / ``SetAttribute(...)``, and
``Text`` clashes with ``OpenXmlLeafElement::GetText()`` / ``SetText()``.

PascalCase property names already keep generated accessors clear of C++ keyword
collisions (``Get``/``Set`` prefix + initial capital => never matches a lowercase
keyword), so only base-class method shadowing is a *real* clash. This module
renames such property names by appending a ``Value`` suffix so the generated
accessor no longer shadows. The XML attribute/element name (QName) is unaffected
-- only the C++ accessor identifier changes -- so serialization round-trip is
preserved.
"""

# Public methods on the handwritten base classes whose names a generated
# Get{Prop}/Set{Prop} accessor must not shadow. Sources:
#   include/openxml/core/OpenXmlElement.hpp
#   include/openxml/core/OpenXmlCompositeElement.hpp
#   include/openxml/core/OpenXmlLeafElement.hpp
#   include/openxml/core/OpenXmlLeafTextElement.hpp
BASE_METHODS = frozenset({
    # OpenXmlElement
    "GetLocalName", "GetNamespaceUri", "GetPrefix", "GetQualifiedName",
    "GetParent", "SetParent", "GetDepth", "GetNextSibling", "GetPreviousSibling",
    "GetAncestors", "GetAncestor", "Remove", "Clone", "CloneNode",
    "GetAttribute", "SetAttribute", "HasAttribute", "RemoveAttribute",
    "GetAttributeNames", "HasAttributes", "GetAttributes", "ClearAllAttributes",
    "SetAttributes", "GetExtendedAttributes", "SetExtendedAttribute",
    "ClearExtendedAttribute", "HasExtendedAttributes", "IsEmpty",
    "GetMCAttributes", "SetMCAttributes", "HasMCAttributes",
    "GetNamespaceDeclarations", "AddNamespaceDeclaration", "RemoveNamespaceDeclaration",
    "ToXmlString", "GetOuterXml", "GetInnerXml", "HasInnerContent",
    "GetTextContent", "AddAnnotation",
    "RemoveAnnotations", "CreateFeatures", "IsRoot", "IsChildValid", "IsAttributeValid",
    # OpenXmlCompositeElement
    "GetChildren", "GetChildCount", "HasChildren", "GetFirstChild", "GetLastChild",
    "GetChildAt", "GetChildElements", "GetChildElementsView", "AppendChild",
    "PrependChild", "InsertBefore", "InsertAfter", "InsertAt", "RemoveChild",
    "RemoveChildAt", "RemoveAllChildren", "GetDescendants",
    # OpenXmlLeafElement / OpenXmlLeafTextElement
    "GetText", "SetText", "ClearText", "GetTextLength", "AppendText",
    "PrependText", "InsertText", "Find",
})


def sanitize_property_name(prop):
    """Rename ``prop`` if its ``Get{Prop}``/``Set{Prop}`` accessor would shadow
    a handwritten base-class method. Appends ``Value`` and returns the (possibly
    unchanged) property name. Empty input is passed through unchanged.

    Note: C++ keyword collisions are *not* checked here -- generated accessors
    carry a ``Get``/``Set`` prefix plus an initial capital, so they can never
    match a lowercase keyword. Only base-class method shadowing is a real clash.
    """
    if not prop:
        return prop
    if ("Get" + prop) in BASE_METHODS or ("Set" + prop) in BASE_METHODS:
        return prop + "Value"
    return prop
