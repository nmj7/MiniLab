#include "minilab/Builtins.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "minilab/Errors.hpp"

namespace minilab {

namespace {

using M = Matrix<double>;
using Args = std::vector<Value>;
using Result = std::optional<Value>;

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kMaxElements = 1e8;

const char* const kSingularWarning = "Matrix is singular to working precision.";

// ---- Argument helpers ------------------------------------------------------------

const M& arg(const Args& args, std::size_t i) { return args[i].matrix(); }

bool isVector(const M& m) { return m.rows() == 1 || m.cols() == 1; }

double scalarArg(const Args& args, std::size_t i, const std::string& fn) {
    const M& m = arg(args, i);
    if (!m.isScalar()) {
        throw ArgumentError("Argument " + std::to_string(i + 1) + " of '" + fn +
                            "' must be a scalar.");
    }
    return m(0, 0);
}

[[noreturn]] void tooLarge() {
    throw MiniLabError("Maximum variable size allowed by the program is exceeded.");
}

// A size input: an integer, with negatives meaning 0, as in MATLAB.
std::size_t sizeValue(double v) {
    if (std::isnan(v) || (std::isfinite(v) && v != std::floor(v))) {
        throw ArgumentError("Size inputs must be integers.");
    }
    if (v <= 0) return 0;
    if (v > kMaxElements) tooLarge();
    return static_cast<std::size_t>(v);
}

// Matrix dimensions from size arguments starting at `first`: none gives 1x1,
// one scalar n gives n x n, a [m n] vector or two scalars give m x n.
std::pair<std::size_t, std::size_t> dimsArgs(const Args& args, std::size_t first,
                                             const std::string& fn) {
    std::pair<std::size_t, std::size_t> dims{1, 1};
    const std::size_t count = args.size() - first;
    if (count == 1) {
        const M& m = arg(args, first);
        if (m.isScalar()) {
            dims = {sizeValue(m(0, 0)), sizeValue(m(0, 0))};
        } else if (m.rows() == 1 && m.cols() == 2) {
            dims = {sizeValue(m(0, 0)), sizeValue(m(0, 1))};
        } else {
            throw ArgumentError("Size vector for '" + fn + "' must have two elements.");
        }
    } else if (count == 2) {
        dims = {sizeValue(scalarArg(args, first, fn)), sizeValue(scalarArg(args, first + 1, fn))};
    }
    if (static_cast<double>(dims.first) * static_cast<double>(dims.second) > kMaxElements) {
        tooLarge();
    }
    return dims;
}

// The `dim` argument of sum and mean: 1 (down columns) or 2 (along rows).
int dimArg(const Args& args, std::size_t i, const std::string& fn) {
    const double d = scalarArg(args, i, fn);
    if (d != 1.0 && d != 2.0) throw ArgumentError("Dimension argument must be 1 or 2.");
    return static_cast<int>(d);
}

void requireSquare(const M& m) {
    if (!m.isSquare()) throw DimensionError("Matrix must be square (" + m.shapeString() + ").");
}

// Element k of `m` in column-major (MATLAB) order.
double columnMajor(const M& m, std::size_t k) { return m(k % m.rows(), k / m.rows()); }

// ---- Reductions --------------------------------------------------------------------

// MATLAB's default dimension: along a row vector, otherwise down columns.
int defaultDim(const M& m) { return m.rows() == 1 ? 2 : 1; }

// Applies f to each column (dim 1, giving a row) or each row (dim 2, giving
// a column). f receives the slice's values.
template <typename F>
M reduce(const M& m, int dim, F f) {
    std::vector<double> slice;
    if (dim == 1) {
        M out(1, m.cols());
        for (std::size_t j = 0; j < m.cols(); ++j) {
            slice.clear();
            for (std::size_t i = 0; i < m.rows(); ++i) slice.push_back(m(i, j));
            out(0, j) = f(slice);
        }
        return out;
    }
    M out(m.rows(), 1);
    for (std::size_t i = 0; i < m.rows(); ++i) {
        slice.clear();
        for (std::size_t j = 0; j < m.cols(); ++j) slice.push_back(m(i, j));
        out(i, 0) = f(slice);
    }
    return out;
}

double sumOf(const std::vector<double>& v) {
    double s = 0;
    for (double x : v) s += x;
    return s;
}

double meanOf(const std::vector<double>& v) {
    return v.empty() ? kNaN : sumOf(v) / static_cast<double>(v.size());
}

// Largest (or smallest) value, ignoring NaN unless every value is NaN.
template <typename Better>
double extremeOf(const std::vector<double>& v, Better better) {
    double best = kNaN;
    for (double x : v) {
        if (std::isnan(x)) continue;
        if (std::isnan(best) || better(x, best)) best = x;
    }
    return best;
}

Result sumLike(const Args& args, const std::string& fn,
               double (*f)(const std::vector<double>&), double emptyValue) {
    const M& a = arg(args, 0);
    if (args.size() == 1 && a.rows() == 0 && a.cols() == 0) return Value::scalar(emptyValue);
    const int dim = args.size() == 2 ? dimArg(args, 1, fn) : defaultDim(a);
    return Value(reduce(a, dim, f));
}

template <typename Better>
Result extreme(const Args& args, const char* fn, Better better) {
    const M& a = arg(args, 0);
    if (args.size() == 2) {
        return Value(a.elementwise(arg(args, 1), fn, [&](double x, double y) {
            if (std::isnan(x)) return y;
            if (std::isnan(y)) return x;
            return better(y, x) ? y : x;
        }));
    }
    if (a.isEmpty()) return Value(M());
    return Value(reduce(a, defaultDim(a), [&](const std::vector<double>& v) {
        return extremeOf(v, better);
    }));
}

// ---- Linear algebra helpers -----------------------------------------------------------

// Eigenvalues of a symmetric matrix by the cyclic Jacobi method.
std::vector<double> symmetricEigenvalues(M a) {
    const std::size_t n = a.rows();
    for (int sweep = 0; sweep < 100; ++sweep) {
        double off = 0.0;
        double total = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                total += a(i, j) * a(i, j);
                if (i != j) off += a(i, j) * a(i, j);
            }
        }
        if (off <= 1e-30 * total) break;
        for (std::size_t p = 0; p < n; ++p) {
            for (std::size_t q = p + 1; q < n; ++q) {
                if (a(p, q) == 0.0) continue;
                const double theta = (a(q, q) - a(p, p)) / (2.0 * a(p, q));
                const double t = (theta >= 0 ? 1.0 : -1.0) /
                                 (std::abs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0);
                const double s = t * c;
                for (std::size_t k = 0; k < n; ++k) {  // columns p and q
                    const double akp = a(k, p);
                    const double akq = a(k, q);
                    a(k, p) = c * akp - s * akq;
                    a(k, q) = s * akp + c * akq;
                }
                for (std::size_t k = 0; k < n; ++k) {  // rows p and q
                    const double apk = a(p, k);
                    const double aqk = a(q, k);
                    a(p, k) = c * apk - s * aqk;
                    a(q, k) = s * apk + c * aqk;
                }
            }
        }
    }
    std::vector<double> values(n);
    for (std::size_t i = 0; i < n; ++i) values[i] = a(i, i);
    return values;
}

double vectorNorm(const M& v, double p) {
    const std::vector<double>& x = v.data();
    if (p == kInf || p == -kInf) {
        double best = p > 0 ? 0.0 : kInf;
        for (double e : x) best = p > 0 ? std::max(best, std::abs(e)) : std::min(best, std::abs(e));
        return best;
    }
    if (p == 2.0) {
        double r = 0.0;
        for (double e : x) r = std::hypot(r, e);
        return r;
    }
    if (p == 1.0) {
        double s = 0.0;
        for (double e : x) s += std::abs(e);
        return s;
    }
    if (!(p >= 1.0)) throw ArgumentError("The norm type must be at least 1, Inf or -Inf.");
    double s = 0.0;
    for (double e : x) s += std::pow(std::abs(e), p);
    return std::pow(s, 1.0 / p);
}

double matrixNorm(const M& a, double p) {
    if (p == 2.0) {
        const std::vector<double> eig = symmetricEigenvalues(a.transpose() * a);
        double largest = 0.0;
        for (double e : eig) largest = std::max(largest, e);
        return std::sqrt(largest);
    }
    if (p == 1.0 || p == kInf) {
        const M sums = reduce(a.map([](double x) { return std::abs(x); }), p == 1.0 ? 1 : 2,
                              sumOf);
        return *std::max_element(sums.data().begin(), sums.data().end());
    }
    throw ArgumentError("Matrix norms support only p = 1, 2 and Inf.");
}

// ---- Built-in functions ------------------------------------------------------------------

// Construction

Result builtinZeros(const Args& args, CallContext&) {
    const auto [r, c] = dimsArgs(args, 0, "zeros");
    return Value(M(r, c, 0.0));
}

Result builtinOnes(const Args& args, CallContext&) {
    const auto [r, c] = dimsArgs(args, 0, "ones");
    return Value(M(r, c, 1.0));
}

Result builtinEye(const Args& args, CallContext&) {
    const auto [r, c] = dimsArgs(args, 0, "eye");
    M out(r, c);
    for (std::size_t i = 0; i < std::min(r, c); ++i) out(i, i) = 1.0;
    return Value(out);
}

// Uniform values in (0, 1) from the session's 64-bit Mersenne Twister, filled
// in column-major order so rand(3,1) and rand(1,3) give the same numbers.
Result builtinRand(const Args& args, CallContext& context) {
    const auto [r, c] = dimsArgs(args, 0, "rand");
    M out(r, c);
    for (std::size_t j = 0; j < c; ++j) {
        for (std::size_t i = 0; i < r; ++i) {
            const auto bits = static_cast<double>(context.rng() >> 11);  // 53 random bits
            out(i, j) = (bits + 0.5) / 9007199254740992.0;              // / 2^53
        }
    }
    return Value(out);
}

// rng(seed) restarts the random sequence, so later rand calls repeat.
Result builtinRng(const Args& args, CallContext& context) {
    const double seed = scalarArg(args, 0, "rng");
    if (!(seed >= 0) || seed != std::floor(seed) || seed > 4294967295.0) {
        throw ArgumentError("Seed must be a non-negative integer less than 2^32.");
    }
    context.rng.seed(static_cast<std::uint64_t>(seed));
    return std::nullopt;
}

Result builtinLinspace(const Args& args, CallContext&) {
    const double a = scalarArg(args, 0, "linspace");
    const double b = scalarArg(args, 1, "linspace");
    double count = args.size() == 3 ? scalarArg(args, 2, "linspace") : 100.0;
    if (std::isnan(count)) throw ArgumentError("The number of points must be a number.");
    count = std::floor(count);
    if (count < 1) return Value(M(1, 0));
    if (count > kMaxElements) tooLarge();
    const auto n = static_cast<std::size_t>(count);
    M out(1, n);
    for (std::size_t i = 0; i < n; ++i) {
        out(0, i) = n == 1 ? b : a + (b - a) * static_cast<double>(i) / static_cast<double>(n - 1);
    }
    out(0, n - 1) = b;
    return Value(out);
}

// Shape

Result builtinSize(const Args& args, CallContext&) {
    const M& a = arg(args, 0);
    if (args.size() == 1) {
        return Value(M{{static_cast<double>(a.rows()), static_cast<double>(a.cols())}});
    }
    const double dim = scalarArg(args, 1, "size");
    if (!(dim >= 1) || dim != std::floor(dim)) {
        throw ArgumentError("Dimension argument must be a positive integer.");
    }
    if (dim == 1) return Value::scalar(static_cast<double>(a.rows()));
    if (dim == 2) return Value::scalar(static_cast<double>(a.cols()));
    return Value::scalar(1);
}

Result builtinNumel(const Args& args, CallContext&) {
    return Value::scalar(static_cast<double>(arg(args, 0).numel()));
}

Result builtinLength(const Args& args, CallContext&) {
    const M& a = arg(args, 0);
    return Value::scalar(a.isEmpty() ? 0.0 : static_cast<double>(std::max(a.rows(), a.cols())));
}

// reshape keeps MATLAB's column-major element order.
Result builtinReshape(const Args& args, CallContext&) {
    const M& a = arg(args, 0);
    const auto [r, c] = dimsArgs(args, 1, "reshape");
    if (r * c != a.numel()) {
        throw DimensionError("Number of elements must not change (" + a.shapeString() + " has " +
                             std::to_string(a.numel()) + ", " + std::to_string(r) + "x" +
                             std::to_string(c) + " needs " + std::to_string(r * c) + ").");
    }
    M out(r, c);
    for (std::size_t k = 0; k < a.numel(); ++k) out(k % r, k / r) = columnMajor(a, k);
    return Value(out);
}

// Linear algebra

Result builtinDet(const Args& args, CallContext&) {
    return Value::scalar(arg(args, 0).determinant());
}

// A singular matrix gives an Inf matrix and a warning, as in MATLAB.
Result builtinInv(const Args& args, CallContext& context) {
    const M& a = arg(args, 0);
    try {
        return Value(a.inverse());
    } catch (const SingularMatrixError&) {
        context.warnings.push_back(kSingularWarning);
        return Value(M(a.rows(), a.cols(), kInf));
    }
}

Result builtinTrace(const Args& args, CallContext&) {
    const M& a = arg(args, 0);
    requireSquare(a);
    double t = 0.0;
    for (std::size_t i = 0; i < a.rows(); ++i) t += a(i, i);
    return Value::scalar(t);
}

Result builtinRank(const Args& args, CallContext&) {
    return Value::scalar(static_cast<double>(arg(args, 0).rank()));
}

// norm(v) is the Euclidean length; norm(v, p) the p-norm. For matrices,
// norm(A) is the 2-norm (largest singular value), and p may be 1 or Inf.
Result builtinNorm(const Args& args, CallContext&) {
    const M& a = arg(args, 0);
    const double p = args.size() == 2 ? scalarArg(args, 1, "norm") : 2.0;
    if (a.isEmpty()) return Value::scalar(0);
    return Value::scalar(isVector(a) ? vectorNorm(a, p) : matrixNorm(a, p));
}

// Reductions

Result builtinSum(const Args& args, CallContext&) { return sumLike(args, "sum", sumOf, 0.0); }
Result builtinMean(const Args& args, CallContext&) {
    return sumLike(args, "mean", meanOf, kNaN);
}
Result builtinMax(const Args& args, CallContext&) {
    return extreme(args, "max", [](double x, double best) { return x > best; });
}
Result builtinMin(const Args& args, CallContext&) {
    return extreme(args, "min", [](double x, double best) { return x < best; });
}

// Element-wise math: wraps a scalar function as a built-in.
template <typename F>
BuiltinFn elementwise(F f) {
    return [f](const Args& args, CallContext&) -> Result { return Value(arg(args, 0).map(f)); };
}

// Plotting and workspace

// plot(y) or plot(x, y): stores the points for the frontend; returns nothing.
Result builtinPlot(const Args& args, CallContext& context) {
    const M& y = arg(args, args.size() - 1);
    if (!isVector(y) || (args.size() == 2 && !isVector(arg(args, 0)))) {
        throw ArgumentError("plot expects vector inputs.");
    }
    PlotData data;
    data.y = y.data();
    if (args.size() == 2) {
        data.x = arg(args, 0).data();
        if (data.x.size() != data.y.size()) throw DimensionError("Vectors must be the same length.");
    } else {
        for (std::size_t i = 0; i < data.y.size(); ++i) data.x.push_back(static_cast<double>(i + 1));
    }
    context.plot = std::move(data);
    return std::nullopt;
}

Result builtinClear(const Args&, CallContext& context) {
    context.env.clear();
    return std::nullopt;
}

Result builtinWho(const Args&, CallContext& context) {
    const auto& vars = context.env.variables();
    if (vars.empty()) return std::nullopt;
    std::string text = "Your variables are:\n";
    bool first = true;
    for (const auto& entry : vars) {
        if (!first) text += "  ";
        text += entry.first;
        first = false;
    }
    context.messages.push_back(text);
    return std::nullopt;
}

BuiltinFn constant(double value) {
    return [value](const Args&, CallContext&) -> Result { return Value::scalar(value); };
}

BuiltinRegistry makeStandardRegistry() {
    BuiltinRegistry r;
    // Construction
    r.add({"zeros", 0, 2, builtinZeros});
    r.add({"ones", 0, 2, builtinOnes});
    r.add({"eye", 0, 2, builtinEye});
    r.add({"rand", 0, 2, builtinRand});
    r.add({"rng", 1, 1, builtinRng});
    r.add({"linspace", 2, 3, builtinLinspace});
    // Shape
    r.add({"size", 1, 2, builtinSize});
    r.add({"numel", 1, 1, builtinNumel});
    r.add({"length", 1, 1, builtinLength});
    r.add({"reshape", 2, 3, builtinReshape});
    // Linear algebra
    r.add({"det", 1, 1, builtinDet});
    r.add({"inv", 1, 1, builtinInv});
    r.add({"trace", 1, 1, builtinTrace});
    r.add({"rank", 1, 1, builtinRank});
    r.add({"norm", 1, 2, builtinNorm});
    // Reductions
    r.add({"sum", 1, 2, builtinSum});
    r.add({"mean", 1, 2, builtinMean});
    r.add({"max", 1, 2, builtinMax});
    r.add({"min", 1, 2, builtinMin});
    // Element-wise math
    r.add({"abs", 1, 1, elementwise([](double x) { return std::abs(x); })});
    r.add({"sqrt", 1, 1, elementwise([](double x) { return std::sqrt(x); })});
    r.add({"exp", 1, 1, elementwise([](double x) { return std::exp(x); })});
    r.add({"log", 1, 1, elementwise([](double x) { return std::log(x); })});
    r.add({"sin", 1, 1, elementwise([](double x) { return std::sin(x); })});
    r.add({"cos", 1, 1, elementwise([](double x) { return std::cos(x); })});
    r.add({"round", 1, 1, elementwise([](double x) { return std::round(x); })});
    // Plotting and workspace
    r.add({"plot", 1, 2, builtinPlot});
    r.add({"clear", 0, 0, builtinClear});
    r.add({"who", 0, 0, builtinWho});
    // Constants
    r.add({"pi", 0, 0, constant(3.14159265358979323846)});
    r.add({"e", 0, 0, constant(2.71828182845904523536)});
    r.add({"Inf", 0, 0, constant(kInf)});
    r.add({"inf", 0, 0, constant(kInf)});
    r.add({"NaN", 0, 0, constant(kNaN)});
    r.add({"nan", 0, 0, constant(kNaN)});
    return r;
}

}  // namespace

const BuiltinRegistry& BuiltinRegistry::standard() {
    static const BuiltinRegistry registry = makeStandardRegistry();
    return registry;
}

void BuiltinRegistry::add(Builtin builtin) {
    std::string name = builtin.name;
    entries_[std::move(name)] = std::move(builtin);
}

const Builtin* BuiltinRegistry::find(const std::string& name) const {
    const auto it = entries_.find(name);
    return it == entries_.end() ? nullptr : &it->second;
}

std::optional<Value> BuiltinRegistry::call(const std::string& name, const std::vector<Value>& args,
                                           CallContext& context) const {
    const Builtin* builtin = find(name);
    if (!builtin) throw UndefinedNameError("Unrecognized function or variable '" + name + "'.");
    if (args.size() > builtin->maxArgs) {
        throw ArgumentError("Too many input arguments for '" + name + "'.");
    }
    if (args.size() < builtin->minArgs) {
        throw ArgumentError("Not enough input arguments for '" + name + "'.");
    }
    return builtin->fn(args, context);
}

}  // namespace minilab
