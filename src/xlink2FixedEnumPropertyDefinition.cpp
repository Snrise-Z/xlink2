#include "xlink2/xlink2EnumPropertyDefinition.h"

namespace xlink2 {
// The fixed-size enum property definitions are not constructed anywhere yet, so force their
// instantiation here so that the compiler emits them like every other translation unit would.
template class FixedEnumPropertyDefinition<3>;
template class FixedEnumPropertyDefinition<4>;
template class FixedEnumPropertyDefinition<9>;
template class FixedEnumPropertyDefinition<11>;
}  // namespace xlink2
