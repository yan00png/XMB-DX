#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "kv.h"

/* acha a linha da chave: inicio/fim da linha e valor aparado */
static int Find(const Kv *kv, const char *key, int *ls, int *le, char *val, int nval)
{
    const char *t = kv->buf; int i = 0, len = kv->len;
    while (i < len)
    {
        int s = i, e = i;
        while (e < len && t[e] != '\n') e++;
        int next = e < len ? e + 1 : e;
        int a = s; while (a < e && (t[a] == ' ' || t[a] == '\t')) a++;
        if (a < e && t[a] != '#' && t[a] != ';')
        {
            int c = a; while (c < e && t[c] != ':') c++;
            if (c < e)
            {
                int ke = c; while (ke > a && (t[ke - 1] == ' ' || t[ke - 1] == '\t')) ke--;
                if ((int)strlen(key) == ke - a && !strncasecmp(t + a, key, ke - a))
                {
                    int vs = c + 1; while (vs < e && (t[vs] == ' ' || t[vs] == '\t')) vs++;
                    int ve = e; while (ve > vs && (t[ve - 1] == ' ' || t[ve - 1] == '\t' || t[ve - 1] == '\r')) ve--;
                    if (val) { int l = ve - vs < nval - 1 ? ve - vs : nval - 1; memcpy(val, t + vs, l); val[l] = 0; }
                    *ls = s; *le = next;
                    return 1;
                }
            }
        }
        i = next;
    }
    return 0;
}

int KvFind(const Kv *kv, const char *key, char *val, int nval)
{
    int ls, le;
    return Find(kv, key, &ls, &le, val, nval);
}

int KvPut(Kv *kv, const char *key, const char *val)
{
    int ls, le; char line[300];
    while (Find(kv, key, &ls, &le, NULL, 0))                  /* tira todas as ocorrencias */
    { memmove(kv->buf + ls, kv->buf + le, kv->len - le + 1); kv->len -= le - ls; }
    if (val)
    {
        snprintf(line, sizeof line, "%s: %s\n", key, val);
        int l = (int)strlen(line);
        if (kv->len > 0 && kv->buf[kv->len - 1] != '\n' && kv->len + 1 < kv->cap) kv->buf[kv->len++] = '\n';
        if (kv->len + l >= kv->cap - 1) return -3;
        memcpy(kv->buf + kv->len, line, l); kv->len += l; kv->buf[kv->len] = 0;
    }
    return 0;
}

int KvHasPrefix(const Kv *kv, const char *prefix)
{
    size_t pl = strlen(prefix); int i = 0;
    while (i < kv->len)
    {
        int a = i; while (a < kv->len && (kv->buf[a] == ' ' || kv->buf[a] == '\t')) a++;
        if (kv->len - a >= (int)pl && !strncasecmp(kv->buf + a, prefix, pl)) return 1;
        while (i < kv->len && kv->buf[i] != '\n') i++;
        i++;
    }
    return 0;
}
