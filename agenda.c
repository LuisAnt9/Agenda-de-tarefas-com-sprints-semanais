#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

typedef struct Tarefa {
    int id;
    char titulo[80];
    char descricao[200];
    int prioridade;
    char prazo[11];
    char status[20];
    int inSprint;
    struct Tarefa *ant, *prox;
} Tarefa;

typedef struct NodoFila {
    Tarefa *tarefa;
    struct NodoFila *prox;
} NodoFila;

typedef struct {
    NodoFila *inicio, *fim;
} Fila;

typedef enum {
    ACT_ADD,
    ACT_DELETE,
    ACT_EDIT,
    ACT_STATUS,
    ACT_ENQUEUE,
    ACT_DEQUEUE
} ActionType;

typedef struct NodoPilha {
    ActionType tipo;
    Tarefa snapshot;
    int idAfetado;
    int wasInSprint;
    struct NodoPilha *prox;
} NodoPilha;

static void trim_nl(char *s){
    size_t n = strlen(s);
    if(n && s[n-1]=='\n') s[n-1]=0;
}

static void lower_str(char *s){
    for(;*s;++s) *s = (char)tolower((unsigned char)*s);
}

static int parseData(const char *ddmmaa, int *d, int *m, int *a){
    if(sscanf(ddmmaa, "%2d/%2d/%4d", d,m,a)==3) return 1;
    return 0;
}
static int comparaDatas(const char *p1, const char *p2){
    int d1,m1,a1,d2,m2,a2;
    if(!parseData(p1,&d1,&m1,&a1)) return 0;
    if(!parseData(p2,&d2,&m2,&a2)) return 0;
    if(a1!=a2) return (a1<a2)?-1:1;
    if(m1!=m2) return (m1<m2)?-1:1;
    if(d1!=d2) return (d1<d2)?-1:1;
    return 0;
}

static void fila_init(Fila *f){ f->inicio=f->fim=NULL; }

static int fila_contem(Fila *f, Tarefa *t){
    for(NodoFila *n=f->inicio; n; n=n->prox) if(n->tarefa==t) return 1;
    return 0;
}

static void fila_enfileirar(Fila *f, Tarefa *t){
    if(fila_contem(f,t)) return;
    NodoFila *n = (NodoFila*)malloc(sizeof(NodoFila));
    n->tarefa=t; n->prox=NULL;
    if(f->fim) f->fim->prox=n; else f->inicio=n;
    f->fim=n;
    t->inSprint=1;
}

static int fila_remover_por_tarefa(Fila *f, Tarefa *t){
    NodoFila *ant=NULL, *cur=f->inicio;
    while(cur){
        if(cur->tarefa==t){
            if(ant) ant->prox=cur->prox; else f->inicio=cur->prox;
            if(cur==f->fim) f->fim=ant;
            free(cur);
            t->inSprint=0;
            return 1;
        }
        ant=cur; cur=cur->prox;
    }
    return 0;
}

static void sprint_listar(Fila f){
    printf("\n---- Sprint Backlog ----\n");
    if(!f.inicio){ printf("(vazio)\n"); return; }
    for(NodoFila *n=f.inicio; n; n=n->prox){
        printf("ID: %d | %s | Prioridade:%d | Prazo:%s | Status:%s\n",
               n->tarefa->id, n->tarefa->titulo, n->tarefa->prioridade,
               n->tarefa->prazo, n->tarefa->status);
    }
}

static void push(NodoPilha **topo, ActionType tipo, Tarefa *snap, int idAfetado, int wasInSprint){
    NodoPilha *n=(NodoPilha*)malloc(sizeof(NodoPilha));
    n->tipo=tipo;
    if(snap) n->snapshot=*snap; else memset(&n->snapshot,0,sizeof(Tarefa));
    n->idAfetado=idAfetado;
    n->wasInSprint=wasInSprint;
    n->prox=*topo;
    *topo=n;
}

static int pop(NodoPilha **topo, NodoPilha *out){
    if(!*topo) return 0;
    NodoPilha *n=*topo;
    if(out) *out=*n;
    *topo=n->prox;
    free(n);
    return 1;
}

static Tarefa* criar_tarefa(int id, const char *titulo, const char *desc, int pri, const char *prazo){
    Tarefa *t = (Tarefa*)malloc(sizeof(Tarefa));
    t->id=id;
    strncpy(t->titulo,titulo,sizeof(t->titulo)); t->titulo[sizeof(t->titulo)-1]=0;
    strncpy(t->descricao,desc,sizeof(t->descricao)); t->descricao[sizeof(t->descricao)-1]=0;
    t->prioridade=pri;
    strncpy(t->prazo,prazo,sizeof(t->prazo)); t->prazo[sizeof(t->prazo)-1]=0;
    strcpy(t->status,"Pendente");
    t->inSprint=0;
    t->ant=t->prox=NULL;
    return t;
}

static void lista_inserir_fim(Tarefa **inicio, Tarefa *nova){
    if(!*inicio){ *inicio=nova; return; }
    Tarefa *a=*inicio; while(a->prox) a=a->prox;
    a->prox=nova; nova->ant=a;
}

static Tarefa* lista_buscar_por_id(Tarefa *inicio, int id){
    for(;inicio;inicio=inicio->prox) if(inicio->id==id) return inicio;
    return NULL;
}

static int lista_remover_por_id(Tarefa **inicio, int id){
    Tarefa *t = lista_buscar_por_id(*inicio,id);
    if(!t) return 0;
    if(t->ant) t->ant->prox=t->prox; else *inicio=t->prox;
    if(t->prox) t->prox->ant=t->ant;
    free(t);
    return 1;
}

static void lista_listar(Tarefa *inicio){
    printf("\n---- Lista de Tarefas ----\n");
    if(!inicio){ printf("(vazia)\n"); return; }
    for(;inicio;inicio=inicio->prox){
        printf("ID:%d | %s | Pri:%d | Prazo:%s | Status:%s | Sprint:%s\n",
               inicio->id, inicio->titulo, inicio->prioridade, inicio->prazo,
               inicio->status, inicio->inSprint?"Sim":"Nao");
    }
}

static void lista_buscar(Tarefa *inicio, const char *query){
    char q[128]; strncpy(q,query,sizeof(q)); q[sizeof(q)-1]=0; lower_str(q);
    int achou=0;
    for(;inicio;inicio=inicio->prox){
        char t[200], d[300];
        strncpy(t,inicio->titulo,sizeof(t)); t[sizeof(t)-1]=0; lower_str(t);
        strncpy(d,inicio->descricao,sizeof(d)); d[sizeof(d)-1]=0; lower_str(d);
        if(strstr(t,q) || strstr(d,q)){
            if(!achou) printf("\nResultados da busca:\n");
            achou=1;
            printf("ID:%d | %s | Pri:%d | Prazo:%s | Status:%s\n",
                   inicio->id, inicio->titulo, inicio->prioridade, inicio->prazo, inicio->status);
        }
    }
    if(!achou) printf("\nNenhuma tarefa encontrada para \"%s\".\n", query);
}

static void lista_ordenar_por_prioridade(Tarefa **inicio){
    if(!*inicio || !(*inicio)->prox) return;
    Tarefa *i=(*inicio)->prox;
    while(i){
        Tarefa *x=i; i=i->prox;
        if(x->ant) x->ant->prox=x->prox;
        if(x->prox) x->prox->ant=x->ant;
        if(x==*inicio) *inicio=x->prox;
        x->ant=x->prox=NULL;
        Tarefa *p=*inicio, *prev=NULL;
        while(p && p->prioridade <= x->prioridade){ prev=p; p=p->prox; }
        if(!prev){
            x->prox=*inicio; if(*inicio) (*inicio)->ant=x;
            *inicio=x;
        } else {
            x->prox=prev->prox; x->ant=prev;
            if(prev->prox) prev->prox->ant=x;
            prev->prox=x;
        }
    }
}

static void lista_ordenar_por_prazo(Tarefa **inicio){
    if(!*inicio || !(*inicio)->prox) return;
    Tarefa *i=(*inicio)->prox;
    while(i){
        Tarefa *x=i; i=i->prox;
        if(x->ant) x->ant->prox=x->prox;
        if(x->prox) x->prox->ant=x->ant;
        if(x==*inicio) *inicio=x->prox;
        x->ant=x->prox=NULL;
        Tarefa *p=*inicio, *prev=NULL;
        while(p && comparaDatas(p->prazo, x->prazo) <= 0){ prev=p; p=p->prox; }
        if(!prev){
            x->prox=*inicio; if(*inicio) (*inicio)->ant=x;
            *inicio=x;
        } else {
            x->prox=prev->prox; x->ant=prev;
            if(prev->prox) prev->prox->ant=x;
            prev->prox=x;
        }
    }
}

static void criar_tarefa_interativa(Tarefa **lista, int *nextId, NodoPilha **undo){
    char titulo[80], desc[200], prazo[11];
    int pri;
    printf("Titulo: "); fgets(titulo,sizeof(titulo),stdin); trim_nl(titulo);
    printf("Descricao: "); fgets(desc,sizeof(desc),stdin); trim_nl(desc);
    printf("Prioridade (1=Alta,2=Media,3=Baixa): "); scanf("%d",&pri); getchar();
    printf("Prazo (dd/mm/aaaa): "); scanf("%10s",prazo); getchar();
    Tarefa *t=criar_tarefa((*nextId)++,titulo,desc,pri,prazo);
    lista_inserir_fim(lista,t);
    push(undo, ACT_ADD, t, t->id, 0);
    printf("Tarefa criada com ID %d.\n", t->id);
}

static void editar_tarefa(Tarefa *t, NodoPilha **undo){
    if(!t){ printf("Tarefa inexistente.\n"); return; }
    Tarefa before=*t;
    char buf[210];
    int pri;
    printf("Novo titulo (enter p/ manter): "); fgets(buf,sizeof(buf),stdin);
    if(strcmp(buf,"\n")!=0){ trim_nl(buf); strncpy(t->titulo,buf,sizeof(t->titulo)); t->titulo[sizeof(t->titulo)-1]=0; }
    printf("Nova descricao (enter p/ manter): "); fgets(buf,sizeof(buf),stdin);
    if(strcmp(buf,"\n")!=0){ trim_nl(buf); strncpy(t->descricao,buf,sizeof(t->descricao)); t->descricao[sizeof(t->descricao)-1]=0; }
    printf("Nova prioridade (1/2/3, 0 p/ manter): "); scanf("%d",&pri); getchar();
    if(pri==1||pri==2||pri==3) t->prioridade=pri;
    printf("Novo prazo (dd/mm/aaaa ou enter p/ manter): "); fgets(buf,sizeof(buf),stdin);
    if(strcmp(buf,"\n")!=0){ trim_nl(buf); strncpy(t->prazo,buf,sizeof(t->prazo)); t->prazo[sizeof(t->prazo)-1]=0; }
    push(undo, ACT_EDIT, &before, t->id, before.inSprint);
    printf("Tarefa %d atualizada.\n", t->id);
}

static void remover_tarefa(Tarefa **lista, Fila *sprint, int id, NodoPilha **undo){
    Tarefa *t = lista_buscar_por_id(*lista,id);
    if(!t){ printf("Nao encontrada.\n"); return; }
    Tarefa before=*t;
    if(t->inSprint) fila_remover_por_tarefa(sprint,t);
    if(t->ant) t->ant->prox=t->prox; else *lista=t->prox;
    if(t->prox) t->prox->ant=t->ant;
    free(t);
    push(undo, ACT_DELETE, &before, id, before.inSprint);
    printf("Tarefa %d removida.\n", id);
}

static void marcar_concluida(Tarefa *t, Fila *sprint, NodoPilha **undo){
    if(!t){ printf("Tarefa inexistente.\n"); return; }
    Tarefa before=*t;
    strcpy(t->status,"Concluida");
    if(t->inSprint) fila_remover_por_tarefa(sprint,t);
    push(undo, ACT_STATUS, &before, t->id, before.inSprint);
    printf("Tarefa %d marcada como concluida.\n", t->id);
}

static void adicionar_ao_sprint(Fila *sprint, Tarefa *t, NodoPilha **undo){
    if(!t){ printf("Tarefa inexistente.\n"); return; }
    if(strcmp(t->status,"Concluida")==0){
        printf("Nao e possivel enfileirar tarefa concluida.\n");
        return;
    }
    if(!t->inSprint){
        fila_enfileirar(sprint,t);
        push(undo, ACT_ENQUEUE, NULL, t->id, 0);
        printf("Tarefa %d adicionada ao sprint.\n", t->id);
    } else {
        printf("Tarefa ja esta no sprint.\n");
    }
}

static void desfazer(Tarefa **lista, Fila *sprint, NodoPilha **undo, int *nextId){
    NodoPilha op;
    if(!pop(undo,&op)){ printf("Nada para desfazer.\n"); return; }

    switch(op.tipo){
        case ACT_ADD: {
            if(lista_remover_por_id(lista, op.idAfetado))
                printf("Undo: removida tarefa %d (criacao desfeita).\n", op.idAfetado);
            else
                printf("Undo falhou: tarefa %d nao encontrada.\n", op.idAfetado);
        } break;
        case ACT_DELETE: {
            Tarefa *rest = criar_tarefa(op.snapshot.id, op.snapshot.titulo, op.snapshot.descricao,
                                        op.snapshot.prioridade, op.snapshot.prazo);
            strncpy(rest->status, op.snapshot.status, sizeof(rest->status));
            rest->inSprint=0;
            lista_inserir_fim(lista,rest);
            if(op.wasInSprint){
                fila_enfileirar(sprint,rest);
            }
            if(rest->id >= *nextId) *nextId = rest->id + 1;
            printf("Undo: restaurada tarefa %d.\n", rest->id);
        } break;
        case ACT_EDIT: {
            Tarefa *t = lista_buscar_por_id(*lista, op.snapshot.id);
            if(!t){ printf("Undo falhou: tarefa nao existe mais.\n"); break; }
            int wasIn = t->inSprint;
            *t = op.snapshot;
            if(op.snapshot.inSprint && !wasIn) fila_enfileirar(sprint,t);
            if(!op.snapshot.inSprint && wasIn) fila_remover_por_tarefa(sprint,t);
            printf("Undo: edicao da tarefa %d desfeita.\n", t->id);
        } break;
        case ACT_STATUS: {
            Tarefa *t = lista_buscar_por_id(*lista, op.snapshot.id);
            if(!t){ printf("Undo falhou: tarefa nao existe mais.\n"); break; }
            int wasIn = t->inSprint;
            *t = op.snapshot;
            if(op.snapshot.inSprint && !wasIn) fila_enfileirar(sprint,t);
            if(!op.snapshot.inSprint && wasIn) fila_remover_por_tarefa(sprint,t);
            printf("Undo: status da tarefa %d restaurado.\n", t->id);
        } break;
        case ACT_ENQUEUE: {
            Tarefa *t = lista_buscar_por_id(*lista, op.idAfetado);
            if(t && t->inSprint){
                fila_remover_por_tarefa(sprint,t);
                printf("Undo: tarefa %d removida do sprint.\n", t->id);
            } else {
                printf("Undo aviso: tarefa nao estava no sprint.\n");
            }
        } break;
        case ACT_DEQUEUE: {
            Tarefa *t = lista_buscar_por_id(*lista, op.idAfetado);
            if(t && !t->inSprint){
                fila_enfileirar(sprint,t);
                printf("Undo: tarefa %d recolocada no sprint.\n", t->id);
            } else {
                printf("Undo aviso: tarefa ja estava no sprint.\n");
            }
        } break;
    }
}

static void relatorio_sprint(Fila *sprint){
    int pend=0, conc=0;
    for(NodoFila *n=sprint->inicio; n; n=n->prox){
        if(strcmp(n->tarefa->status,"Concluida")==0) conc++;
        else pend++;
    }
    printf("\n=== Relatorio do Sprint ===\n");
    printf("Pendentes: %d | Concluidas (no sprint): %d\n", pend, conc);
    if(!sprint->inicio){ printf("(Sprint vazio)\n"); return; }

    int modo;
    printf("Ordenar exibicao por: 1=Prioridade  2=Prazo  0=Sem ordenacao : ");
    scanf("%d",&modo); getchar();

    int count=0;
    for(NodoFila *n=sprint->inicio; n; n=n->prox) count++;
    Tarefa **vet = (Tarefa**)malloc(sizeof(Tarefa*)*count);
    int i=0; for(NodoFila *n=sprint->inicio; n; n=n->prox) vet[i++]=n->tarefa;

    if(modo==1){
        for(int k=1;k<count;k++){
            Tarefa *x=vet[k]; int j=k-1;
            while(j>=0 && vet[j]->prioridade > x->prioridade){ vet[j+1]=vet[j]; j--; }
            vet[j+1]=x;
        }
    } else if(modo==2){
        for(int k=1;k<count;k++){
            Tarefa *x=vet[k]; int j=k-1;
            while(j>=0 && comparaDatas(vet[j]->prazo, x->prazo) > 0){ vet[j+1]=vet[j]; j--; }
            vet[j+1]=x;
        }
    }

    printf("\n-- Sprint (exibicao");
    if(modo==1) printf(" por prioridade");
    else if(modo==2) printf(" por prazo");
    printf(") --\n");
    for(i=0;i<count;i++){
        printf("ID:%d | %s | Pri:%d | Prazo:%s | Status:%s\n",
               vet[i]->id, vet[i]->titulo, vet[i]->prioridade, vet[i]->prazo, vet[i]->status);
    }
    free(vet);
}

static void menu(){
    printf("\n==== Agenda de Tarefas ====\n");
    printf("1. Criar tarefa\n");
    printf("2. Listar tarefas\n");
    printf("3. Editar tarefa\n");
    printf("4. Remover tarefa\n");
    printf("5. Buscar tarefas (substring)\n");
    printf("6. Ordenar tarefas (1=Prioridade, 2=Prazo)\n");
    printf("7. Adicionar tarefa ao Sprint\n");
    printf("8. Listar Sprint\n");
    printf("9. Marcar como concluida\n");
    printf("10. Desfazer ultima acao\n");
    printf("11. Relatorio do Sprint\n");
    printf("0. Sair\n");
    printf("Escolha: ");
}

int main(void){
    Tarefa *lista=NULL;
    Fila sprint; fila_init(&sprint);
    NodoPilha *undo=NULL;
    int nextId=1;
    int opcao;
    do{
        menu();
        if(scanf("%d",&opcao)!=1){
            int c; while((c=getchar())!='\n' && c!=EOF);
            continue;
        }
        getchar();
        if(opcao==1){
            criar_tarefa_interativa(&lista,&nextId,&undo);
        } else if(opcao==2){
            lista_listar(lista);
        } else if(opcao==3){
            int id; printf("ID da tarefa para editar: "); scanf("%d",&id); getchar();
            Tarefa *t=lista_buscar_por_id(lista,id);
            editar_tarefa(t,&undo);
        } else if(opcao==4){
            int id; printf("ID da tarefa para remover: "); scanf("%d",&id); getchar();
            remover_tarefa(&lista,&sprint,id,&undo);
        } else if(opcao==5){
            char q[128]; printf("Buscar por: "); fgets(q,sizeof(q),stdin); trim_nl(q);
            lista_buscar(lista,q);
        } else if(opcao==6){
            int m; printf("Ordenar por (1=Prioridade, 2=Prazo): "); scanf("%d",&m); getchar();
            if(m==1){ lista_ordenar_por_prioridade(&lista); printf("Ordenado por prioridade.\n"); }
            else if(m==2){ lista_ordenar_por_prazo(&lista); printf("Ordenado por prazo.\n"); }
            else printf("Opcao invalida.\n");
        } else if(opcao==7){
            int id; printf("ID da tarefa para Sprint: "); scanf("%d",&id); getchar();
            Tarefa *t=lista_buscar_por_id(lista,id);
            adicionar_ao_sprint(&sprint,t,&undo);
        } else if(opcao==8){
            sprint_listar(sprint);
        } else if(opcao==9){
            int id; printf("ID da tarefa para concluir: "); scanf("%d",&id); getchar();
            Tarefa *t=lista_buscar_por_id(lista,id);
            marcar_concluida(t,&sprint,&undo);
        } else if(opcao==10){
            desfazer(&lista,&sprint,&undo,&nextId);
        } else if(opcao==11){
            relatorio_sprint(&sprint);
        } else if(opcao==0){
            printf("Saindo...\n");
        } else {
            printf("Opcao invalida.\n");
        }
    } while(opcao!=0);

    while(lista){ Tarefa *n=lista->prox; free(lista); lista=n; }
    while(sprint.inicio){ NodoFila *n=sprint.inicio->prox; free(sprint.inicio); sprint.inicio=n; }
    while(undo){ NodoPilha *n=undo->prox; free(undo); undo=n; }
    return 0;
}
