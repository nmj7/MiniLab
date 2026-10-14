% Source: hand-computed. trace([1 2; 3 4]) = 5; norm([3 4]) = 5; the 2-norm
% of [1 2; 3 4] is sqrt((30 + sqrt(884)) / 2) = 5.4650 to four decimals.
A = [1 2; 3 4];
trace(A)
rank(A)
rank([1 2; 2 4])
norm([3 4])
norm(A)
