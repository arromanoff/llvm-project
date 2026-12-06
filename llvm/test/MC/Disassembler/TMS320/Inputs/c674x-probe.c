// TI CGT 8.3.15 (run in a scratch directory):
// cl6x --silicon_version=6740 --abi=eabi --opt_level=1 --no_compress \
//   --disable_software_pipeline --keep_asm --compile_only c674x-probe.c \
//   --output_file=c674x-probe.o
// dis6x --all --hex c674x-probe.o
int add_ints(int a, int b) { return a + b; }
float add_floats(float a, float b) { return a + b; }
unsigned increment(volatile unsigned *p) {
  unsigned value = *p + 1;
  *p = value;
  return value;
}
