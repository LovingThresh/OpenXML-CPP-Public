# NOTICE — OpenXML Schema Data

The files in this directory are **derived from the [dotnet/Open-XML-SDK](https://github.com/dotnet/Open-XML-SDK)**
repository (upstream baseline `v3.3.0`, path `data/`), with local adaptations
documented below. They are **not part of this repository's original source**.

## License

These data files inherit the license of their upstream source. The
[dotnet/Open-XML-SDK](https://github.com/dotnet/Open-XML-SDK) repository is released
under the **MIT License**:

```text
The MIT License (MIT)

Copyright (c) .NET Foundation and Contributors

All rights reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

These files are auto-generated and files in this directory should not be changed
without the appropriate changes in the back end processor.

## Local Derived Modifications

Compared with upstream `dotnet/Open-XML-SDK` `v3.3.0`, three files carry local adaptations:

- `data/namespaces.json`: added `CppNamespace` mappings for C++ code generation.
- `data/parts/RdRichValueWebImagePart.json`: adjusted `RelationshipType` casing.
- `data/schemas/schemas_openxmlformats_org_wordprocessingml_2006_main.json`: updated footnote/endnote particle occurrence rules.

## Files

- `namespaces.json`: List of known namespaces and their prefixes
- `schematrons.json`: Schematron constrain information
- `parts`: Directory contains information about each part
- `schemas`: Directory contains information about each schema element separated by namespace
- `typed`: Directory contains information used for generating strongly typed classes separated by namespace
