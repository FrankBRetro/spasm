#include "T.H"
#include <stdio.h>
/* total is a
   comment here: total */
static int total = 5;            // total too
enum { RED, GREEN };
typedef struct Pt { int x, y; } Pt;
int twice(int n);
static int add(int total2, Pt *p)
{
    int n = total2, *q = &n;
    p->x = n * GREEN;
    return *q + total;
}
int main(void)
{
    Pt pt; int n = 3;
    char *s = "total";
    printf("%d %d\n", add(n, &pt), twice(LIMIT) + total);
    return 0;
}
