/* What BASIC programs do with every letter of a text. Copyright (c) 2027 Francis C Bullen. MIT licence. */
const char *b_scan(const char *p, const char *end, int c)       /* where the first c is, or end */
{
    while (p < end && *p != (char)c)
    {
        p++;
    }
    return p;
}
void b_case(char *to, const char *from, int n, int first, int last)     /* n is at least 1 */
{
    while (n-- > 0)
    {
        int c = (unsigned char)*from++;
        *to++ = c >= first && c <= last ? c ^ 32 : c;
    }
}
