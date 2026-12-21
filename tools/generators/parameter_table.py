#!/usr/bin/env python3
"""Shared id-range carve-out helper for the parameter table checker."""

PREFIX_DEFAULT_IDS = ((1521, 1525),)


def carve_out(ranges: list[tuple[int, int]],
              gaps: tuple[tuple[int, int], ...] = PREFIX_DEFAULT_IDS,
              ) -> list[tuple[int, int]]:
    """Split inclusive id ranges around gap spans (prefix-default rows)."""
    result = []
    for first, last in ranges:
        pieces = [(first, last)]
        for gap_first, gap_last in gaps:
            split = []
            for lo, hi in pieces:
                if gap_last < lo or gap_first > hi:
                    split.append((lo, hi))
                    continue
                if lo < gap_first:
                    split.append((lo, gap_first - 1))
                if gap_last < hi:
                    split.append((gap_last + 1, hi))
            pieces = split
        result.extend(pieces)
    return result

