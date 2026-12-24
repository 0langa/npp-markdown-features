#pragma once

namespace nmf {

// A reading position shared by editor and preview. sourceLine is a 1-based,
// fractional source line matching cmark's data-sourcepos convention; values
// below 1 mean "unknown, use the ratio".
struct ScrollTarget {
    double ratio{0.0};
    double sourceLine{-1.0};
};

ScrollTarget TargetForEditorLine(int firstVisibleLine, double ratio);

// 0-based editor line for a position, or -1 when only the ratio is known.
int EditorLineForTarget(const ScrollTarget& target);

}  // namespace nmf
