/* Unmodified GCC execute test body, GCC 15.3.0.
 * https://github.com/gcc-mirror/gcc/blob/releases/gcc-15.3.0/gcc/testsuite/gcc.c-torture/execute/20040625-1.c
 */
/* From PR target/16176 */
void abort (void);
void exit (int);

struct __attribute__ ((packed)) s { struct s *next; };

struct s * __attribute__ ((noinline))
maybe_next (struct s *s, int t)
{
  if (t)
    s = s->next;
  return s;
}

int main ()
{
  struct s s1, s2;

  s1.next = &s2;
  if (maybe_next (&s1, 1) != &s2)
    abort ();
  exit (0);
}
