// Later-milestone negative input: TI CGT 8.3.15
// cl6x --silicon_version=6740 --abi=eabi --opt_level=2 --compile_only \
//   c674x-loop.c --output_file=c674x-loop.o
// dis6x --all --hex c674x-loop.o
int sum(const int *p, unsigned n) {
  int total = 0;
  unsigned i;
  for (i = 0; i < n; ++i)
    total += p[i];
  return total;
}
