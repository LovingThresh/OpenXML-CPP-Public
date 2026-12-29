"""Emit schema-ordered child accessors and handle exclusive choices."""

from pathlib import Path
from .output import write_if_changed
from .schema_domains import domain
from typing import Iterator, List, Set, Tuple

from .cpp_writer import CppWriter
from .identifiers import sanitize_property_name
from .loaders import GeneratorContext
from .models import ParticleType, SchemaElement, SchemaType


class ChildAccessorWriter:
    """Child setter generation shared by element declarations and definitions."""

    context: GeneratorContext
    order_aware_setters: bool

    def _accessor_owner(self, t: SchemaType, ns: str, includes: list[str]) -> str | None:
        """Order anchors and choice siblings must move with the entire setter family."""
        if not includes or t.is_leaf or not any(self._child_properties(t)):
            return None
        parent = ns.split("::")[1]
        if all(h.split("/")[1] == parent and domain(h) in ("shared", domain(ns)) for h in includes):
            return None
        owners = {domain(h) for h in includes} | {domain(ns)}
        owners.discard("shared")
        if len(owners) > 1:
            raise ValueError(f"Mixed-domain setter family {ns}::{t.class_name}: {owners}")
        return next(iter(owners), "shared")

    def _emit_accessors(self, t: SchemaType, ns: str, includes: list[str], owner: str) -> Path:
        name = ns.replace("::", "/") + "/" + t.class_name
        path = self.src_dir / "accessors" / owner / (name + ".cpp")
        path.parent.mkdir(parents=True, exist_ok=True)
        w = CppWriter()
        w.write_file_header()
        w.write_include(name + ".hpp")
        w.write_includes(includes, system=False)
        w.begin_namespace(ns)
        self._write_child_accessor_impls(w, t, ns)
        w.end_namespace(ns)
        write_if_changed(path, w.get_output())
        return path

    def _child_properties(self, schema_type: SchemaType) -> Iterator[Tuple[SchemaElement, str, str]]:
        """Use identical suffixes for duplicate names in declarations and definitions."""
        counts = {}
        for child in schema_type.children:
            name = sanitize_property_name(child.property_name)
            if not name:
                continue
            counts[name] = counts.get(name, 0) + 1
            prop = name if counts[name] == 1 else f"{name}{counts[name]}"
            yield child, prop, self.context.find_class_name(child.name, fully_qualified=True)

    def _direct_sequence_elements(self, schema_type: SchemaType) -> List:
        """Return the DIRECT Element particles of a top-level Sequence particle,
        in schema order. Returns [] unless the content model is a Sequence.

        Only *direct* Element items are returned -- elements nested inside a
        Choice/Group/All (i.e. content-stream children such as runs or
        paragraphs) are excluded, so those are never treated as order-aware and
        their setters keep the legacy AppendChild behavior. This is the safety
        boundary that prevents reordering document content.
        """
        p = schema_type.particle
        if not p or p.kind != ParticleType.Sequence:
            return []
        return [item for item in p.items if item.kind == ParticleType.Element]

    def _is_strict_sequence(self, schema_type: SchemaType) -> bool:
        """True when the content model is a Sequence built only from Element,
        Sequence and Group particles, so every child has exactly one legal
        position. Any Choice/All/Any anywhere in the tree (body, p, tc, tbl, tr:
        content streams) makes the order free, and reordering would shuffle
        document content, so the flag stays false."""
        p = schema_type.particle
        if not p or p.kind != ParticleType.Sequence or not p.items:
            return False

        def ordered(node) -> bool:
            if node.kind == ParticleType.Element:
                return True
            if node.kind in (ParticleType.Sequence, ParticleType.Group):
                return all(ordered(item) for item in node.items)
            return False

        return ordered(p)

    def _flattened_element_locals(self, schema_type: SchemaType) -> List[str]:
        """All element local names in the particle tree, in document order
        (deduplicated, first occurrence wins). Used only to build the InsertBefore
        anchor chain so a single-occurrence prefix element (e.g. w:pPr) can be
        positioned before content-stream children (runs) that follow it. The
        content children themselves are never given order-aware setters.
        """
        p = schema_type.particle
        if not p:
            return []

        result: List[str] = []

        def walk(particle) -> None:
            if particle.kind == ParticleType.Element:
                local = particle.name.qname.name
                if local and local not in result:
                    result.append(local)
            for item in particle.items:
                walk(item)

        walk(p)
        return result

    def _element_max_occurs(self, particle) -> int:
        """Max occurs of an Element particle (default 1; 0 = unbounded, the
        C#-compatible convention: ParticleVersion.max == 0 means unbounded)."""
        if particle.occurs:
            return particle.occurs[0].max
        return 1

    def _multi_value_child_locals(self, schema_type: SchemaType) -> Set[str]:
        """Local names of child elements whose maxOccurs > 1 (multi-valued).

        Walks the full particle tree (including nested Choice/Group/All) so
        content-stream children such as runs and paragraphs are detected, not
        just direct Sequence members. These get extra Get{Prop}s() /
        Append{Prop}() accessors (C4) alongside the existing Get{Prop}() /
        Set{Prop}(), so callers can enumerate every instance of a repeating
        child instead of only the first. Same-name elements in different
        branches are collapsed into one entry (set membership is all we need).
        """
        result: Set[str] = set()
        p = schema_type.particle
        if not p:
            return result

        def walk(particle) -> None:
            if particle.kind == ParticleType.Element:
                local = particle.name.qname.name
                if local:
                    mo = self._element_max_occurs(particle)
                    if mo > 1 or mo == 0:  # >1 or unbounded (0)
                        result.add(local)
            for item in particle.items:
                walk(item)

        walk(p)
        return result

    def _choice_sibling_classes(self, schema_type: SchemaType) -> dict:
        """Maps a child local name to the fully-qualified classes of its
        mutually-exclusive siblings inside a Choice particle (C3).

        For each Choice particle in the content model, its direct Element
        children form an exclusive group: setting one option must clear the
        others so the serialized document never carries two siblings from the
        same Choice. Only *direct* Element children of a Choice are grouped
        (members nested in a child Sequence/Choice belong to a different group).

        Returns ``{child_local: [sibling_class, ...]}`` (deduped, order-preserving).
        """
        result: dict = {}
        p = schema_type.particle
        if not p:
            return result

        def walk(particle) -> None:
            if particle.kind == ParticleType.Choice:
                members = []  # (local, fully_qualified_class)
                for it in particle.items:
                    if it.kind == ParticleType.Element and it.name.qname.name:
                        cls = self.context.find_class_name(it.name, fully_qualified=True)
                        if cls:
                            members.append((it.name.qname.name, cls))
                for local, _cls in members:
                    bucket = result.setdefault(local, [])
                    for other_local, other_cls in members:
                        if other_local != local and other_cls not in bucket:
                            bucket.append(other_cls)
            for it in particle.items:
                walk(it)

        walk(p)
        return result

    def _write_child_accessors(self, w: CppWriter, schema_type: SchemaType,
                               cpp_namespace: str) -> None:
        """Write child element accessor declarations."""
        X = "OPENXML_GENERATED_API "
        w.writeln("// ===== Child Element Accessors =====")
        w.newline()

        # C4: local names of multi-valued children (maxOccurs > 1) -> these get
        # extra Get{Prop}s()/Append{Prop}() accessors to enumerate all instances.
        multi_locals = self._multi_value_child_locals(schema_type)

        for child, prop_name, child_class in self._child_properties(schema_type):
            doc = child.property_comments or f"Gets the {prop_name} child element."

            w.write_doc_comment(doc, returns=f"Pointer to {prop_name} or nullptr")
            w.writeln(f"[[nodiscard]] {X}auto Get{prop_name}() -> {child_class}*;")
            w.newline()

            # Const version
            w.writeln(f"[[nodiscard]] {X}auto Get{prop_name}() const -> const {child_class}*;")
            w.newline()

            # Setter
            w.write_doc_comment(f"Sets the {prop_name} child element.",
                               params={"element": "The element to set"})
            w.writeln(f"{X}void Set{prop_name}(std::unique_ptr<{child_class}> element);")
            w.newline()

            # C4: multi-valued children also get collection accessors.
            if child.name.qname.name in multi_locals:
                w.write_doc_comment(f"Gets all {prop_name} child elements.",
                                   returns=f"Vector of {prop_name} pointers")
                w.writeln(f"[[nodiscard]] {X}auto Get{prop_name}s() -> std::vector<{child_class}*>;")
                w.newline()
                w.writeln(f"[[nodiscard]] {X}auto Get{prop_name}s() const -> std::vector<const {child_class}*>;")
                w.newline()
                w.write_doc_comment(f"Appends a {prop_name} child element and returns a reference to it.",
                                   params={"element": "The element to append"})
                w.writeln(f"{X}auto Append{prop_name}(std::unique_ptr<{child_class}> element) -> {child_class}&;")
                w.newline()

    def _write_child_accessor_impls(self, w: CppWriter, schema_type: SchemaType,
                                    cpp_namespace: str) -> None:
        """Write child accessor implementations."""
        cls = schema_type.class_name

        # Order-aware setter support (Phase 4): the direct Element children of a
        # top-level Sequence particle, in schema order. Used to position
        # single-occurrence children at their schema-mandated location instead
        # of always appending to the end.
        direct_elements = self._direct_sequence_elements(schema_type) if self.order_aware_setters else []
        # local name -> (rank, max_occurs) for O(1) lookup (discriminator).
        order_index = {}
        for rank, item in enumerate(direct_elements):
            local = item.name.qname.name
            if local not in order_index:  # first occurrence wins (schema order)
                order_index[local] = (rank, self._element_max_occurs(item))
        # Full document-order element list (incl. content children) used only to
        # build InsertBefore anchor chains for order-aware setters.
        flattened_locals = self._flattened_element_locals(schema_type) if self.order_aware_setters else []

        # C4: multi-valued children (maxOccurs > 1) also get Get{Prop}s()/
        # Append{Prop}() implementations to enumerate all instances.
        multi_locals = self._multi_value_child_locals(schema_type)

        # C3: children inside a Choice particle -> their mutually-exclusive
        # sibling classes, so the setter can clear the other options.
        choice_siblings = self._choice_sibling_classes(schema_type)

        for child, prop, child_class in self._child_properties(schema_type):

            # Non-const getter
            w.writeln(f"auto {cls}::Get{prop}() -> {child_class}* {{")
            w.indent()
            w.writeln(f"return GetFirstChild<{child_class}>();")
            w.dedent()
            w.writeln("}")
            w.newline()

            # Const getter
            w.writeln(f"auto {cls}::Get{prop}() const -> const {child_class}* {{")
            w.indent()
            w.writeln(f"return GetFirstChild<{child_class}>();")
            w.dedent()
            w.writeln("}")
            w.newline()

            # Determine whether this child is an order-aware, single-occurrence
            # element of a top-level Sequence (safe to reposition). Content-stream
            # children (max>1, or nested in Choice/Group) keep AppendChild.
            child_local = child.name.qname.name
            order_entry = order_index.get(child_local)
            is_order_aware = (
                order_entry is not None and order_entry[1] == 1
            )

            # Setter
            w.writeln(f"void {cls}::Set{prop}(std::unique_ptr<{child_class}> element) {{")
            w.indent()
            if is_order_aware:
                # Order-aware: preserve schema position.
                # 1) If a same-type child already exists, replace it in place
                #    (keeps its current position) or remove it.
                w.writeln(f"if (auto* existing = GetFirstChild<{child_class}>()) {{")
                w.indent()
                w.writeln("if (element) {")
                w.indent()
                w.writeln("ReplaceChild(existing, std::move(element));")
                w.dedent()
                w.writeln("} else {")
                w.indent()
                w.writeln("RemoveChild(existing);")
                w.dedent()
                w.writeln("}")
                w.writeln("return;")
                w.dedent()
                w.writeln("}")
                # 2) New child: insert before the first present sibling whose
                #    schema position is later than this child's, in ascending
                #    document order. The candidate set is drawn from the typed
                #    children (which carry class info) and ordered by the full
                #    flattened particle order, so a prefix element like pPr can
                #    anchor before content-stream children (runs) that follow it.
                w.writeln("if (element) {")
                w.indent()
                target_fi = flattened_locals.index(child_local) if child_local in flattened_locals else -1
                # Candidate anchors: every *distinct typed child class* whose
                # document-order position is later than this child's. Deduping by
                # resolved class (not by local name) is essential because distinct
                # namespaces can share a local name -- e.g. w:r (wordprocessing::Run)
                # and m:r (math::Run) are both legitimate anchor targets and must
                # both be emitted, otherwise a prefix element like pPr fails to
                # anchor before a w:r run and falls through to AppendChild.
                anchors = []  # (fi, class_name)
                seen_anchor_classes = set()
                for c in schema_type.children:
                    c_local = c.name.qname.name
                    if not c_local or c_local == child_local:
                        continue
                    if c_local not in flattened_locals:
                        continue
                    anchor_class = self.context.find_class_name(c.name, fully_qualified=True)
                    if not anchor_class or anchor_class in seen_anchor_classes:
                        continue
                    fi = flattened_locals.index(c_local)
                    if fi <= target_fi:
                        continue
                    anchors.append((fi, anchor_class))
                    seen_anchor_classes.add(anchor_class)
                anchors.sort(key=lambda x: x[0])
                emitted_anchor = False
                for _, anchor_class in anchors:
                    w.writeln(f"if (auto* anchor = GetFirstChild<{anchor_class}>()) {{")
                    w.indent()
                    w.writeln("InsertBefore(std::move(element), anchor);")
                    w.dedent()
                    w.writeln("} else")
                    emitted_anchor = True
                if emitted_anchor:
                    # No later sibling present -> append (correct tail position).
                    w.writeln("{ AppendChild(std::move(element)); }")
                else:
                    # No known later siblings -> append is the correct position.
                    w.writeln("AppendChild(std::move(element));")
                w.dedent()
                w.writeln("}")
            else:
                # Legacy: remove existing then append (order is content-defined;
                # the setter must not reposition content-stream children).
                # C3: clear mutually-exclusive Choice siblings first -- setting
                # one option removes the others so the document never carries
                # two siblings from the same Choice.
                for sib_class in choice_siblings.get(child_local, []):
                    w.writeln(f"if (auto* s = GetFirstChild<{sib_class}>()) {{ RemoveChild(s); }}")
                w.writeln(f"// Remove existing child of this type if present")
                w.writeln(f"if (auto* existing = GetFirstChild<{child_class}>()) {{")
                w.indent()
                w.writeln("RemoveChild(existing);")
                w.dedent()
                w.writeln("}")
                w.writeln("if (element) {")
                w.indent()
                w.writeln("AppendChild(std::move(element));")
                w.dedent()
                w.writeln("}")
            w.dedent()
            w.writeln("}")
            w.newline()

            # C4: multi-valued children also get collection accessors that
            # enumerate every instance and append a new one.
            if child.name.qname.name in multi_locals:
                # Get{Prop}s() (non-const)
                w.writeln(f"auto {cls}::Get{prop}s() -> std::vector<{child_class}*> {{")
                w.indent()
                w.writeln(f"std::vector<{child_class}*> result;")
                w.writeln("for (const auto& elem : GetChildren()) {")
                w.indent()
                w.writeln(f"if (auto* p = elem->As<{child_class}>()) result.push_back(p);")
                w.dedent()
                w.writeln("}")
                w.writeln("return result;")
                w.dedent()
                w.writeln("}")
                w.newline()
                # Get{Prop}s() const
                w.writeln(f"auto {cls}::Get{prop}s() const -> std::vector<const {child_class}*> {{")
                w.indent()
                w.writeln(f"std::vector<const {child_class}*> result;")
                w.writeln("for (const auto& elem : GetChildren()) {")
                w.indent()
                w.writeln(f"if (const auto* p = elem->As<{child_class}>()) result.push_back(p);")
                w.dedent()
                w.writeln("}")
                w.writeln("return result;")
                w.dedent()
                w.writeln("}")
                w.newline()
                # Append{Prop}()
                w.writeln(f"auto {cls}::Append{prop}(std::unique_ptr<{child_class}> element) -> {child_class}& {{")
                w.indent()
                w.writeln(f"{child_class}* raw = element.get();")
                w.writeln("AppendChild(std::move(element));")
                w.writeln("return *raw;")
                w.dedent()
                w.writeln("}")
                w.newline()
