//! Flat-indexed OMML math tree arena builder matching the C ABI v4 contract.

use openxml_sys as sys;

pub const OMML_NONE: u32 = u32::MAX;

/// Display mode for an inserted OMML formula.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OmmlDisplayMode {
    Inline,
    Display,
}

impl OmmlDisplayMode {
    pub(crate) fn as_raw(self) -> u8 {
        match self {
            Self::Inline => sys::OPENXML_OMML_DISPLAY_MODE_INLINE as u8,
            Self::Display => sys::OPENXML_OMML_DISPLAY_MODE_DISPLAY as u8,
        }
    }
}

/// Fraction rendering style.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OmmlFracType {
    Bar,
    Skewed,
    Linear,
    NoBar,
}

impl OmmlFracType {
    pub(crate) fn as_raw(self) -> u8 {
        match self {
            Self::Bar => sys::OPENXML_OMML_FRAC_TYPE_BAR as u8,
            Self::Skewed => sys::OPENXML_OMML_FRAC_TYPE_SKEWED as u8,
            Self::Linear => sys::OPENXML_OMML_FRAC_TYPE_LINEAR as u8,
            Self::NoBar => sys::OPENXML_OMML_FRAC_TYPE_NO_BAR as u8,
        }
    }
}

/// Slot role assigned to a child node inside an OMML parent element.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OmmlRole {
    None,
    Body,
    Num,
    Den,
    RadE,
    Base,
    Sup,
    Sub,
    Deg,
    Lim,
}

impl OmmlRole {
    pub(crate) fn as_raw(self) -> u16 {
        match self {
            Self::None => sys::OPENXML_OMML_SLOT_ROLE_NONE as u16,
            Self::Body => sys::OPENXML_OMML_SLOT_ROLE_BODY as u16,
            Self::Num => sys::OPENXML_OMML_SLOT_ROLE_NUM as u16,
            Self::Den => sys::OPENXML_OMML_SLOT_ROLE_DEN as u16,
            Self::RadE => sys::OPENXML_OMML_SLOT_ROLE_RAD_E as u16,
            Self::Base => sys::OPENXML_OMML_SLOT_ROLE_BASE as u16,
            Self::Sup => sys::OPENXML_OMML_SLOT_ROLE_SUP as u16,
            Self::Sub => sys::OPENXML_OMML_SLOT_ROLE_SUB as u16,
            Self::Deg => sys::OPENXML_OMML_SLOT_ROLE_DEG as u16,
            Self::Lim => sys::OPENXML_OMML_SLOT_ROLE_LIM as u16,
        }
    }
}

/// Insertion position relative to a paragraph anchor locator.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum InsertPosition {
    Before,
    After,
    AtOffset(u32),
}

/// Builder producing a flat preorder `openxml_omml_tree_t` node pool.
#[derive(Debug, Clone)]
pub struct OmmlBuilder {
    pub nodes: Vec<sys::openxml_omml_node_t>,
    pub props: Vec<sys::openxml_omml_props_t>,
    pub utf8_pool: Vec<u8>,
    stack: Vec<u32>,
    last_child: Vec<u32>,
    pub display_mode: OmmlDisplayMode,
    pub max_depth_limit: u32,
}

impl OmmlBuilder {
    /// Start a new OMML tree rooted at `OPENXML_OMML_NODE_KIND_ROOT`.
    pub fn new(display_mode: OmmlDisplayMode) -> Self {
        let mut b = Self {
            nodes: Vec::new(),
            props: Vec::new(),
            utf8_pool: Vec::new(),
            stack: Vec::new(),
            last_child: Vec::new(),
            display_mode,
            max_depth_limit: 64,
        };
        b.begin_raw(
            sys::OPENXML_OMML_NODE_KIND_ROOT as u16,
            OmmlRole::None,
            None,
        );
        b
    }

    fn push_props(&mut self, mut p: sys::openxml_omml_props_t) -> u32 {
        p.hdr.struct_size = core::mem::size_of::<sys::openxml_omml_props_t>() as u32;
        let idx = self.props.len() as u32;
        self.props.push(p);
        idx
    }

    fn push_node(
        &mut self,
        kind: u16,
        role: OmmlRole,
        text_offset: u32,
        text_len: u32,
        props_idx: u32,
    ) -> u32 {
        let idx = self.nodes.len() as u32;
        let parent_idx = self.stack.last().copied().unwrap_or(OMML_NONE);
        self.nodes.push(sys::openxml_omml_node_t {
            kind,
            role: role.as_raw(),
            parent_idx,
            first_child_idx: OMML_NONE,
            next_sibling_idx: OMML_NONE,
            text_offset,
            text_len,
            props_idx,
            flags: 0,
        });
        if let Some(&parent) = self.stack.last() {
            let depth = self.last_child.len() - 1;
            let prev = self.last_child[depth];
            if prev == OMML_NONE {
                self.nodes[parent as usize].first_child_idx = idx;
            } else {
                self.nodes[prev as usize].next_sibling_idx = idx;
            }
            self.last_child[depth] = idx;
        }
        idx
    }

    fn begin_raw(&mut self, kind: u16, role: OmmlRole, props: Option<sys::openxml_omml_props_t>) {
        let pidx = props.map(|p| self.push_props(p)).unwrap_or(OMML_NONE);
        let idx = self.push_node(kind, role, 0, 0, pidx);
        self.stack.push(idx);
        self.last_child.push(OMML_NONE);
    }

    /// Append a math text run.
    pub fn run(&mut self, role: OmmlRole, text: &str) -> &mut Self {
        let off = self.utf8_pool.len() as u32;
        let bytes = text.as_bytes();
        self.utf8_pool.extend_from_slice(bytes);
        self.push_node(
            sys::OPENXML_OMML_NODE_KIND_RUN as u16,
            role,
            off,
            bytes.len() as u32,
            OMML_NONE,
        );
        self
    }

    pub fn begin_frac(&mut self, role: OmmlRole, frac_type: OmmlFracType) -> &mut Self {
        let p = sys::openxml_omml_props_t {
            present_bits: [1u64 << 4, 0],
            frac_type: frac_type.as_raw(),
            ..Default::default()
        };
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_FRAC as u16, role, Some(p));
        self
    }

    pub fn begin_rad(&mut self, role: OmmlRole, hide_deg: bool) -> &mut Self {
        let p = sys::openxml_omml_props_t {
            present_bits: [1u64 << 6, 0],
            rad_hide_deg: if hide_deg {
                sys::OPENXML_TRIBOOL_YES
            } else {
                sys::OPENXML_TRIBOOL_NO
            },
            ..Default::default()
        };
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_RAD as u16, role, Some(p));
        self
    }

    pub fn begin_sup(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_SUP as u16, role, None);
        self
    }

    pub fn begin_sub(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_SUB as u16, role, None);
        self
    }

    pub fn begin_sub_sup(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_SUB_SUP as u16, role, None);
        self
    }

    pub fn begin_matrix(&mut self, role: OmmlRole, rows: u16, cols: u16) -> &mut Self {
        let p = sys::openxml_omml_props_t {
            present_bits: [(1u64 << 2) | (1u64 << 3), 0],
            matrix_rows: rows,
            matrix_cols: cols,
            ..Default::default()
        };
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_MATRIX as u16, role, Some(p));
        self
    }

    pub fn begin_delimiter(
        &mut self,
        role: OmmlRole,
        beg: char,
        end: char,
        grow: bool,
    ) -> &mut Self {
        let p = sys::openxml_omml_props_t {
            present_bits: [(1u64 << 0) | (1u64 << 1) | (1u64 << 5), 0],
            begin_char_utf32: beg as u32,
            end_char_utf32: end as u32,
            delim_grow: if grow {
                sys::OPENXML_TRIBOOL_YES
            } else {
                sys::OPENXML_TRIBOOL_NO
            },
            ..Default::default()
        };
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_DELIMITER as u16, role, Some(p));
        self
    }

    pub fn begin_nary(&mut self, role: OmmlRole, op: char, grow: bool) -> &mut Self {
        let p = sys::openxml_omml_props_t {
            present_bits: [(1u64 << 0) | (1u64 << 5), 0],
            begin_char_utf32: op as u32,
            delim_grow: if grow {
                sys::OPENXML_TRIBOOL_YES
            } else {
                sys::OPENXML_TRIBOOL_NO
            },
            ..Default::default()
        };
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_NARY as u16, role, Some(p));
        self
    }

    pub fn begin_lim_low(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_LIM_LOW as u16, role, None);
        self
    }

    pub fn begin_lim_upp(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_LIM_UPP as u16, role, None);
        self
    }

    pub fn begin_group(&mut self, role: OmmlRole) -> &mut Self {
        self.begin_raw(sys::OPENXML_OMML_NODE_KIND_GROUP as u16, role, None);
        self
    }

    /// Close the current container element.
    pub fn end(&mut self) -> &mut Self {
        if self.stack.len() > 1 {
            self.stack.pop();
            self.last_child.pop();
        }
        self
    }

    /// Return `true` when all opened containers have been closed back to root.
    #[inline]
    pub fn is_balanced(&self) -> bool {
        self.stack.len() == 1
    }

    /// Produce a borrowed `openxml_omml_tree_t` referencing `self`'s buffers.
    pub fn as_raw_tree(&self) -> Option<sys::openxml_omml_tree_t> {
        let mut bits = (1u64 << 1) | (1u64 << 2);
        let props_pool = if self.props.is_empty() {
            sys::openxml_slice_t::default()
        } else {
            bits |= 1u64 << 0;
            sys::slice_from_slice(&self.props)?
        };
        let nodes = sys::slice_from_slice(&self.nodes)?;
        let utf8_pool = sys::str_from_bytes(&self.utf8_pool)?;
        Some(sys::openxml_omml_tree_t {
            hdr: sys::openxml_hdr_t {
                struct_size: core::mem::size_of::<sys::openxml_omml_tree_t>() as u32,
                abi_minor: 0,
                flags: 0,
            },
            present_bits: [bits, 0],
            nodes,
            utf8_pool,
            props_pool,
            max_depth_limit: self.max_depth_limit,
            display_mode: self.display_mode.as_raw(),
            _reserved_tail: [0; 3],
        })
    }
}
