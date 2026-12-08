#ifndef EMPACOTADOR_HPP
#define EMPACOTADOR_HPP

#include "grid.h"
#include "molde.h"

struct Componente {
    int id_molde;
    Grid grid;
    int area_retangulo;
};

bool colide_retangulo(const Grid& folha, const Grid& peca, int pos_x, int pos_y);
bool colide_poligono(const Grid& folha, const Grid& peca, int pos_x, int pos_y);
void fixar_peca(Grid& folha, const Grid& peca, int pos_x, int pos_y, int id_molde);
// Aloca o componente na folha e devolve o canto inferior esquerdo em que ele foi fixado
Ponto alocar_componente(Grid& folha, const Componente& comp, int& comprimento_usado);

#endif // EMPACOTADOR_HPP