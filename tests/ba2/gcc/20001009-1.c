/* Unmodified GCC execute test body, GCC 15.3.0.
 * https://github.com/gcc-mirror/gcc/blob/releases/gcc-15.3.0/gcc/testsuite/gcc.c-torture/execute/20001009-1.c
 */
void abort(void);
int a,b;
int
main(void)
{
  int c=-2;
  int d=0xfe;
  int e=a&1;
  int f=b&2;
  if ((char)(c|(e&f)) == (char)d)
    return 0;
  else
    abort();
}
