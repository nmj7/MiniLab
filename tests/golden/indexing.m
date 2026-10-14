% Source: MATLAB documentation, "Array Indexing" (1-based subscripts, linear
% indexing in column-major order, ':' for a whole row or column).
A = [1 2 3; 4 5 6];
A(2, 3)
A(4)
A(2, :)
A(:, 1)
A(:)'
