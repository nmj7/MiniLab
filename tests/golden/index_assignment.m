% Source: MATLAB documentation, "Array Indexing" (assigning to subscripts;
% a scalar right-hand side fills every selected element).
A = zeros(2, 3);
A(1, 2) = 5
A(2, :) = [7 8 9]
A(:, 1) = 1
