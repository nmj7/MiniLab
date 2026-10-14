% Source: MATLAB documentation, "Array Indexing" (index vectors and ranges;
% assigning a vector to a range of elements; a column keeps its orientation).
v = 10:10:50;
v([1 3 5])
v(2:4)
v(2:4) = [7 8 9]
c = v';
c([1 2])
