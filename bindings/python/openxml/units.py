"""Document length and colour value types.

OpenXML measures in EMU (English Metric Units) and writes colours as bare
hex strings. These types keep the unit attached to the number so arithmetic
and comparisons cannot silently mix scales.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Iterator

__all__ = ["Length", "Emu", "Pt", "Cm", "Mm", "Inches", "RGBColor", "Bounds"]


class Length:
    """A length in EMU. Arithmetic stays in the subclass's unit."""

    __slots__ = ("_emu",)

    EMU_PER_INCH = 914400
    EMU_PER_PT = 12700
    EMU_PER_CM = 360000
    EMU_PER_MM = 36000

    def __init__(self, emu: int) -> None:
        self._emu = int(emu)

    def _coerce(self, other: Any) -> int:
        if isinstance(other, Length):
            return other._emu
        if isinstance(other, (int, float)):
            return int(other)
        return NotImplemented  # type: ignore[return-value]

    def __int__(self) -> int:
        return self._emu

    def __index__(self) -> int:
        return self._emu

    def _wrap(self, emu: int) -> "Length":
        """Return a value of the same concrete type, so units survive arithmetic."""
        return type(self).from_emu(emu)

    @classmethod
    def from_emu(cls, emu: int) -> "Length":
        return cls(emu)

    @property
    def emu(self) -> int:
        return self._emu

    @property
    def pt(self) -> float:
        return self._emu / self.EMU_PER_PT

    @property
    def cm(self) -> float:
        return self._emu / self.EMU_PER_CM

    @property
    def mm(self) -> float:
        return self._emu / self.EMU_PER_MM

    @property
    def inches(self) -> float:
        return self._emu / self.EMU_PER_INCH

    def __add__(self, other: Any) -> "Length":
        value = self._coerce(other)
        if value is NotImplemented:
            return NotImplemented
        return self._wrap(self._emu + value)

    def __radd__(self, other: Any) -> "Length":
        return self.__add__(other)

    def __sub__(self, other: Any) -> "Length":
        value = self._coerce(other)
        if value is NotImplemented:
            return NotImplemented
        return self._wrap(self._emu - value)

    def __mul__(self, scalar: Any) -> "Length":
        if not isinstance(scalar, (int, float)):
            return NotImplemented
        return self._wrap(int(self._emu * scalar))

    __rmul__ = __mul__

    def __truediv__(self, scalar: Any) -> "Length":
        if not isinstance(scalar, (int, float)):
            return NotImplemented
        return self._wrap(int(self._emu / scalar))

    def __eq__(self, other: object) -> bool:
        if isinstance(other, Length):
            return self._emu == other._emu
        if isinstance(other, (int, float)):
            return self._emu == int(other)
        return NotImplemented

    def __hash__(self) -> int:
        return hash(self._emu)

    def __lt__(self, other: Any) -> bool:
        value = self._coerce(other)
        return NotImplemented if value is NotImplemented else self._emu < value

    def __le__(self, other: Any) -> bool:
        value = self._coerce(other)
        return NotImplemented if value is NotImplemented else self._emu <= value

    def __gt__(self, other: Any) -> bool:
        value = self._coerce(other)
        return NotImplemented if value is NotImplemented else self._emu > value

    def __ge__(self, other: Any) -> bool:
        value = self._coerce(other)
        return NotImplemented if value is NotImplemented else self._emu >= value

    def __repr__(self) -> str:
        return f"{type(self).__name__}({self._emu})"

    def __str__(self) -> str:
        return f"{self._emu} EMU"


class Emu(Length):
    """A raw EMU count."""

    __slots__ = ()


class Pt(Length):
    """Points (1/72 inch)."""

    __slots__ = ()

    def __init__(self, points: float) -> None:
        super().__init__(round(points * Length.EMU_PER_PT))

    @classmethod
    def from_emu(cls, emu: int) -> "Pt":
        return cls(emu / Length.EMU_PER_PT)


class Cm(Length):
    """Centimetres."""

    __slots__ = ()

    def __init__(self, centimeters: float) -> None:
        super().__init__(round(centimeters * Length.EMU_PER_CM))

    @classmethod
    def from_emu(cls, emu: int) -> "Cm":
        return cls(emu / Length.EMU_PER_CM)


class Mm(Length):
    """Millimetres."""

    __slots__ = ()

    def __init__(self, millimeters: float) -> None:
        super().__init__(round(millimeters * Length.EMU_PER_MM))

    @classmethod
    def from_emu(cls, emu: int) -> "Mm":
        return cls(emu / Length.EMU_PER_MM)


class Inches(Length):
    """Inches."""

    __slots__ = ()

    def __init__(self, inches: float) -> None:
        super().__init__(round(inches * Length.EMU_PER_INCH))

    @classmethod
    def from_emu(cls, emu: int) -> "Inches":
        return cls(emu / Length.EMU_PER_INCH)


class RGBColor:
    """An RGB colour, written to OOXML as six uppercase hex digits (no ``#``)."""

    __slots__ = ("_hex",)

    def __init__(self, *channels: Any) -> None:
        if len(channels) == 1:
            self._hex = self._normalize(channels[0])
        elif len(channels) == 3:
            self._hex = "".join(self._channel(value) for value in channels)
        else:
            raise ValueError("RGBColor takes either one hex string or three 0-255 channels")

    @staticmethod
    def _normalize(value: Any) -> str:
        text = str(value).lstrip("#").strip().upper()
        if len(text) != 6 or any(char not in "0123456789ABCDEF" for char in text):
            raise ValueError(f"{value!r} is not a 6-digit hex colour")
        return text

    @staticmethod
    def _channel(value: Any) -> str:
        number = int(value)
        if not 0 <= number <= 255:
            raise ValueError(f"channel {value!r} is outside 0-255")
        return f"{number:02X}"

    @classmethod
    def from_string(cls, value: str) -> "RGBColor":
        return cls(value)

    @property
    def hex(self) -> str:
        return self._hex

    @property
    def rgb(self) -> tuple[int, int, int]:
        return (int(self._hex[0:2], 16), int(self._hex[2:4], 16), int(self._hex[4:6], 16))

    def __iter__(self) -> Iterator[int]:
        return iter(self.rgb)

    def __eq__(self, other: object) -> bool:
        if isinstance(other, RGBColor):
            return self._hex == other._hex
        if isinstance(other, str):
            try:
                return self._hex == self._normalize(other)
            except ValueError:
                return False
        return NotImplemented

    def __hash__(self) -> int:
        return hash(self._hex)

    def __str__(self) -> str:
        return self._hex

    def __repr__(self) -> str:
        return f"RGBColor({self._hex!r})"


@dataclass(frozen=True, slots=True)
class Bounds:
    """Axis-aligned rectangle measured in EMU-backed :class:`Length` values."""

    left: Length
    top: Length
    width: Length
    height: Length

    def __post_init__(self) -> None:
        for name in ("left", "top", "width", "height"):
            value = getattr(self, name)
            if isinstance(value, bool) or not isinstance(value, (int, Length)):
                raise TypeError(f"{name} must be a Length or integer EMU, got {type(value).__name__}")
            if not isinstance(value, Length):
                object.__setattr__(self, name, Emu(value))

    @classmethod
    def from_emu(cls, left: int, top: int, width: int, height: int) -> "Bounds":
        return cls(Emu(left), Emu(top), Emu(width), Emu(height))

    def _to_bounds(self, *, require_positive_area: bool = True) -> dict[str, int]:
        w = int(self.width)
        h = int(self.height)
        if require_positive_area and (w <= 0 or h <= 0):
            raise ValueError(f"Bounds width and height must be positive EMU, got ({w}, {h})")
        return {"left": int(self.left), "top": int(self.top), "width": w, "height": h}
