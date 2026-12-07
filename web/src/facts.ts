// Short C++ and MATLAB facts the header corgi tells while it walks.

export interface Fact {
  topic: "C++" | "MATLAB";
  text: string;
}

export const FACTS: Fact[] = [
  { topic: "C++", text: "C++ began as \"C with Classes\", started by Bjarne Stroustrup at Bell Labs in 1979." },
  { topic: "C++", text: "It was renamed C++ in 1983. ++ is the increment operator, so the name means \"one more than C\"." },
  { topic: "C++", text: "The first C++ compiler, Cfront, worked by translating C++ into C." },
  { topic: "C++", text: "C++ templates are Turing complete: a compiler can be made to compute anything at compile time." },
  { topic: "C++", text: "RAII frees resources in destructors, even when an exception is thrown. MiniLab never calls new or delete." },
  { topic: "C++", text: "C++17 added std::optional, std::variant, structured bindings and if constexpr." },
  { topic: "C++", text: "std::vector stores elements side by side, which is why MiniLab's i-k-j multiply is about 6x faster than i-j-k." },
  { topic: "C++", text: "Emscripten compiles MiniLab's C++ core to WebAssembly, so the same interpreter runs in this page." },
  { topic: "MATLAB", text: "MATLAB stands for MATrix LABoratory. Cleve Moler wrote the first version in the 1970s for his students." },
  { topic: "MATLAB", text: "The first MATLAB let students use the LINPACK and EISPACK libraries without writing Fortran." },
  { topic: "MATLAB", text: "MathWorks was founded in 1984 to sell MATLAB commercially." },
  { topic: "MATLAB", text: "MATLAB indexes from 1 and stores matrices column by column, so A(3) of a 2x2 matrix is A(1,2)." },
  { topic: "MATLAB", text: "In MATLAB, 2^3^2 is 64, not 512: ^ is evaluated from left to right." },
  { topic: "MATLAB", text: "In MATLAB, -2^2 is -4, because ^ binds tighter than the minus sign." },
  { topic: "MATLAB", text: "A \\ b solves A*x = b, and is usually faster and more accurate than inv(A)*b." },
  { topic: "MATLAB", text: "Every value is a matrix: in MATLAB, and in MiniLab, a plain number is a 1x1 matrix." },
];

/** The fact at position i, wrapping around the list (negative i counts back from the end). */
export function factAt(i: number): Fact {
  const n = FACTS.length;
  return FACTS[((i % n) + n) % n];
}
