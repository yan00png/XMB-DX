#ifndef APPS_H
#define APPS_H
/* Aba Apps: lista os .elf da pasta APPS/ na raiz do pen-drive (e de suas subpastas, um nivel) e da boot neles
 * (IOP reiniciado, como em qualquer ELF comum). */
#define APPS_MAX 200
struct BootReq;
void AppsScan(void);
int  AppsFound(void);                 /* pasta APPS/ existe no USB */
const char *AppsWhere(void);
const char *AppsInfo(void);
int  AppsCount(void);
const char *AppsName(int i);          /* "uLaunchELF" ou "Pasta / arquivo" */
const char *AppsTags(int i);          /* caminho e tamanho */
const char *AppsCheck(int i);
int  AppsLaunch(int i, struct BootReq *r, const char **err);
#endif
