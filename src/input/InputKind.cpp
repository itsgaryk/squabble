#include "input/InputKind.h"

namespace XBJam {

namespace {
EInputKind gKind = EInputKind::Computer;
}  // namespace

EInputKind RetInputKind() { return gKind; }
void SetInputKind(EInputKind kind) { gKind = kind; }

}  // namespace XBJam
