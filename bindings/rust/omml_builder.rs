//! Zero-dependency Rust Arena Builder for flat-indexed OMML math trees.
//! Struct layouts match the OpenXML C ABI v4 contract (x64 & Wasm32).

pub const OMML_NONE: u32 = u32::MAX;

pub const OMML_KIND_ROOT: u16 = 0;
pub const OMML_KIND_RUN: u16 = 1;
pub const OMML_KIND_FRAC: u16 = 2;
pub const OMML_KIND_RAD: u16 = 3;
pub const OMML_KIND_SUP: u16 = 4;
pub const OMML_KIND_SUB: u16 = 5;
pub const OMML_KIND_MATRIX: u16 = 6;
pub const OMML_KIND_DELIMITER: u16 = 7;
pub const OMML_KIND_NARY: u16 = 8;
pub const OMML_KIND_SUB_SUP: u16 = 9;
pub const OMML_KIND_LIM_LOW: u16 = 10;
pub const OMML_KIND_LIM_UPP: u16 = 11;
pub const OMML_KIND_GROUP: u16 = 12;

pub const OMML_ROLE_NONE: u16 = 0;
pub const OMML_ROLE_BODY: u16 = 1;
pub const OMML_ROLE_NUM: u16 = 2;
pub const OMML_ROLE_DEN: u16 = 3;
pub const OMML_ROLE_RAD_E: u16 = 4;
pub const OMML_ROLE_BASE: u16 = 5;
pub const OMML_ROLE_SUP: u16 = 6;
pub const OMML_ROLE_SUB: u16 = 7;
pub const OMML_ROLE_DEG: u16 = 8;
pub const OMML_ROLE_LIM: u16 = 9;

pub const OMML_FRAC_BAR: u8 = 0;
pub const OMML_DISPLAY_INLINE: u8 = 0;
pub const OMML_DISPLAY_BLOCK: u8 = 1;
pub const TRIBOOL_NO: u8 = 1;
pub const TRIBOOL_YES: u8 = 2;

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct OmmlNode {
    pub kind: u16,
    pub role: u16,
    pub parent_idx: u32,
    pub first_child_idx: u32,
    pub next_sibling_idx: u32,
    pub text_offset: u32,
    pub text_len: u32,
    pub props_idx: u32,
    pub flags: u32,
}

#[repr(C, align(4))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct AbiHdr {
    pub struct_size: u32,
    pub abi_minor: u16,
    pub flags: u16,
}

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct AbiStr {
    pub ptr: u64,
    pub byte_len: u32,
    pub reserved: u32,
}

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct AbiSlice {
    pub ptr: u64,
    pub len: u32,
    pub elem_stride: u32,
}

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct OmmlProps {
    pub hdr: AbiHdr,
    pub present_bits: [u64; 2],
    pub begin_char_utf32: u32,
    pub end_char_utf32: u32,
    pub matrix_rows: u16,
    pub matrix_cols: u16,
    pub frac_type: u8,
    pub delim_grow: u8,
    pub rad_hide_deg: u8,
    pub script_style: u8,
}

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct OmmlTree {
    pub hdr: AbiHdr,
    pub present_bits: [u64; 2],
    pub nodes: AbiSlice,
    pub utf8_pool: AbiStr,
    pub props_pool: AbiSlice,
    pub max_depth_limit: u32,
    pub display_mode: u8,
    pub reserved_tail: [u8; 3],
}

#[repr(C, align(8))]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct CmdWordInsertOmml {
    pub hdr: AbiHdr,
    pub present_bits: [u64; 2],
    pub anchor_locator: AbiStr,
    pub tree_ptr: u64,
    pub insert_position: u32,
    pub char_offset_utf8: u32,
}

pub struct OmmlBuilder {
    pub nodes: Vec<OmmlNode>,
    pub props: Vec<OmmlProps>,
    pub utf8_pool: Vec<u8>,
    stack: Vec<u32>,
    last_child: Vec<u32>,
    pub display_mode: u8,
    pub max_depth_limit: u32,
}

impl OmmlBuilder {
    pub fn new(display_mode: u8) -> Self {
        let mut b = Self {
            nodes: Vec::new(),
            props: Vec::new(),
            utf8_pool: Vec::new(),
            stack: Vec::new(),
            last_child: Vec::new(),
            display_mode,
            max_depth_limit: 64,
        };
        b.begin_raw(OMML_KIND_ROOT, OMML_ROLE_NONE, None);
        b
    }

    fn push_props(&mut self, mut p: OmmlProps) -> u32 {
        p.hdr.struct_size = core::mem::size_of::<OmmlProps>() as u32;
        let idx = self.props.len() as u32;
        self.props.push(p);
        idx
    }

    fn push_node(&mut self, kind: u16, role: u16, text_offset: u32, text_len: u32, props_idx: u32) -> u32 {
        let idx = self.nodes.len() as u32;
        let parent_idx = self.stack.last().copied().unwrap_or(OMML_NONE);
        self.nodes.push(OmmlNode {
            kind,
            role,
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

    fn begin_raw(&mut self, kind: u16, role: u16, props: Option<OmmlProps>) {
        let pidx = props.map(|p| self.push_props(p)).unwrap_or(OMML_NONE);
        let idx = self.push_node(kind, role, 0, 0, pidx);
        self.stack.push(idx);
        self.last_child.push(OMML_NONE);
    }

    pub fn run(&mut self, role: u16, text: &str) -> &mut Self {
        let off = self.utf8_pool.len() as u32;
        let bytes = text.as_bytes();
        self.utf8_pool.extend_from_slice(bytes);
        self.push_node(OMML_KIND_RUN, role, off, bytes.len() as u32, OMML_NONE);
        self
    }

    pub fn begin_frac(&mut self, role: u16, frac_type: u8) -> &mut Self {
        let p = OmmlProps {
            present_bits: [1u64 << 4, 0],
            frac_type,
            ..Default::default()
        };
        self.begin_raw(OMML_KIND_FRAC, role, Some(p));
        self
    }

    pub fn begin_rad(&mut self, role: u16, hide_deg: bool) -> &mut Self {
        let p = OmmlProps {
            present_bits: [1u64 << 6, 0],
            rad_hide_deg: if hide_deg { TRIBOOL_YES } else { TRIBOOL_NO },
            ..Default::default()
        };
        self.begin_raw(OMML_KIND_RAD, role, Some(p));
        self
    }

    pub fn begin_sup(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_SUP, role, None);
        self
    }

    pub fn begin_sub(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_SUB, role, None);
        self
    }

    pub fn begin_sub_sup(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_SUB_SUP, role, None);
        self
    }

    pub fn begin_matrix(&mut self, role: u16, rows: u16, cols: u16) -> &mut Self {
        let p = OmmlProps {
            present_bits: [(1u64 << 2) | (1u64 << 3), 0],
            matrix_rows: rows,
            matrix_cols: cols,
            ..Default::default()
        };
        self.begin_raw(OMML_KIND_MATRIX, role, Some(p));
        self
    }

    pub fn begin_delimiter(&mut self, role: u16, beg: u32, end: u32, grow: bool) -> &mut Self {
        let p = OmmlProps {
            present_bits: [(1u64 << 0) | (1u64 << 1) | (1u64 << 5), 0],
            begin_char_utf32: beg,
            end_char_utf32: end,
            delim_grow: if grow { TRIBOOL_YES } else { TRIBOOL_NO },
            ..Default::default()
        };
        self.begin_raw(OMML_KIND_DELIMITER, role, Some(p));
        self
    }

    pub fn begin_nary(&mut self, role: u16, op_cp: u32, grow: bool) -> &mut Self {
        let p = OmmlProps {
            present_bits: [(1u64 << 0) | (1u64 << 5), 0],
            begin_char_utf32: op_cp,
            delim_grow: if grow { TRIBOOL_YES } else { TRIBOOL_NO },
            ..Default::default()
        };
        self.begin_raw(OMML_KIND_NARY, role, Some(p));
        self
    }

    pub fn begin_lim_low(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_LIM_LOW, role, None);
        self
    }

    pub fn begin_lim_upp(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_LIM_UPP, role, None);
        self
    }

    pub fn begin_group(&mut self, role: u16) -> &mut Self {
        self.begin_raw(OMML_KIND_GROUP, role, None);
        self
    }

    pub fn end(&mut self) -> &mut Self {
        if self.stack.len() > 1 {
            self.stack.pop();
            self.last_child.pop();
        }
        self
    }

    pub fn is_balanced(&self) -> bool {
        self.stack.len() == 1
    }

    /// Build a borrowed `OmmlTree` descriptor pointing at `self`'s buffers.
    pub fn as_tree(&self) -> OmmlTree {
        let mut bits = (1u64 << 1) | (1u64 << 2);
        let props_slice = if self.props.is_empty() {
            AbiSlice::default()
        } else {
            bits |= 1u64 << 0;
            AbiSlice {
                ptr: self.props.as_ptr() as u64,
                len: self.props.len() as u32,
                elem_stride: core::mem::size_of::<OmmlProps>() as u32,
            }
        };
        OmmlTree {
            hdr: AbiHdr {
                struct_size: core::mem::size_of::<OmmlTree>() as u32,
                abi_minor: 0,
                flags: 0,
            },
            present_bits: [bits, 0],
            nodes: AbiSlice {
                ptr: self.nodes.as_ptr() as u64,
                len: self.nodes.len() as u32,
                elem_stride: core::mem::size_of::<OmmlNode>() as u32,
            },
            utf8_pool: AbiStr {
                ptr: self.utf8_pool.as_ptr() as u64,
                byte_len: self.utf8_pool.len() as u32,
                reserved: 0,
            },
            props_pool: props_slice,
            max_depth_limit: self.max_depth_limit,
            display_mode: self.display_mode,
            reserved_tail: [0; 3],
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn layout_matches_abi_v4() {
        assert_eq!(core::mem::size_of::<OmmlNode>(), 32);
        assert_eq!(core::mem::size_of::<OmmlProps>(), 32);
        assert_eq!(core::mem::size_of::<OmmlTree>(), 72);
        assert_eq!(core::mem::size_of::<CmdWordInsertOmml>(), 48);
    }

    #[test]
    fn quadratic_formula_preorder() {
        let mut b = OmmlBuilder::new(OMML_DISPLAY_BLOCK);
        b.run(OMML_ROLE_BODY, "x=")
            .begin_frac(OMML_ROLE_BODY, OMML_FRAC_BAR)
            .run(OMML_ROLE_NUM, "-b±")
            .begin_rad(OMML_ROLE_NUM, true)
            .begin_sup(OMML_ROLE_RAD_E)
            .run(OMML_ROLE_BASE, "b")
            .run(OMML_ROLE_SUP, "2")
            .end()
            .run(OMML_ROLE_RAD_E, "-4ac")
            .end()
            .run(OMML_ROLE_DEN, "2a")
            .end();
        assert!(b.is_balanced());
        assert_eq!(b.nodes.len(), 10);
        assert_eq!(b.utf8_pool.len(), 14);
        assert_eq!(b.nodes[9].text_offset, 12);
        assert_eq!(b.nodes[9].text_len, 2);
    }

    #[test]
    fn matrix_integral_and_limit() {
        let mut m = OmmlBuilder::new(OMML_DISPLAY_BLOCK);
        m.begin_delimiter(OMML_ROLE_BODY, b'[' as u32, b']' as u32, true)
            .begin_matrix(OMML_ROLE_BODY, 2, 2)
            .run(OMML_ROLE_BODY, "a")
            .run(OMML_ROLE_BODY, "b")
            .run(OMML_ROLE_BODY, "c")
            .run(OMML_ROLE_BODY, "d")
            .end()
            .end();
        assert!(m.is_balanced());

        let mut i = OmmlBuilder::new(OMML_DISPLAY_BLOCK);
        i.begin_nary(OMML_ROLE_BODY, 0x222B, true)
            .run(OMML_ROLE_SUB, "0")
            .run(OMML_ROLE_SUP, "1")
            .run(OMML_ROLE_BODY, "x^2 dx")
            .end();
        assert!(i.is_balanced());

        let mut l = OmmlBuilder::new(OMML_DISPLAY_INLINE);
        l.begin_lim_low(OMML_ROLE_BODY)
            .run(OMML_ROLE_BASE, "lim")
            .run(OMML_ROLE_LIM, "x→a")
            .end();
        assert!(l.is_balanced());
    }
}
