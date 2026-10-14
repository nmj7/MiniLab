% Source: the spec's example session (x = inv(A) * [5; 6]); A \ b solves
% the same system. Hand check: x = [-4; 4.5] satisfies 1*-4 + 2*4.5 = 5 and
% 3*-4 + 4*4.5 = 6.
A = [1 2; 3 4];
x = inv(A) * [5; 6]
y = A \ [5; 6]
