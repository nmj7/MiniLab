#include "minilab/Matrix.hpp"

namespace minilab {

// Compile every member of the interpreter's matrix type once, here, so that
// errors in rarely used members surface when the core library builds.
template class Matrix<double>;

}  // namespace minilab
