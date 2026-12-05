#ifndef KV_H
#define KV_H
/* Arquivos de texto "chave: valor" (um por linha; '#' e ';' = comentario). Chaves/linhas desconhecidas sao preservadas. */
typedef struct { char *buf; int cap, len; } Kv;
int KvFind(const Kv *kv, const char *key, char *val, int nval);   /* 1 se achou (val recebe o valor aparado) */
int KvPut(Kv *kv, const char *key, const char *val);              /* val NULL = remove; 0 ok, -3 cheio */
int KvHasPrefix(const Kv *kv, const char *prefix);                /* alguma chave comeca com 'prefix'? */
#endif
