#include "core/ScrollSync.h"

#include <algorithm>
#include <cmath>

namespace nmf {

ScrollTarget TargetForEditorLine(int firstVisibleLine, double ratio) {
    return {std::clamp(ratio, 0.0, 1.0), firstVisibleLine >= 0 ? firstVisibleLine + 1.0 : -1.0};
}

int EditorLineForTarget(const ScrollTarget& target) {
    return target.sourceLine >= 1.0 ? static_cast<int>(std::floor(target.sourceLine)) - 1 : -1;
}

}  // namespace nmf
