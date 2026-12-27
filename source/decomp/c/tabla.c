#include "sf3.h"
#include "mensajes.c"
#include "utiles.c"
#include "dano.c"

static const sf3_func sf3_tabla[] = {

    {0x8002b608u, "mensaje_enviar",    8,   0,       t_mensaje_enviar},
    {0x800230e4u, "vec3_a_fijo12",     2,   1,       t_vec3_a_fijo12},
    {0x80043d8cu, "lista_anadir",      2,   1,       t_lista_anadir},
    {0x80042d88u, "bits_quitar",       3,   0,       t_bits_quitar},
    {0x80042dd4u, "bits_poner",        3,   0,       t_bits_poner},
    {0x80042e10u, "bits_contiene",     3,   1,       t_bits_contiene},
    {0x80042e68u, "bits_comunes",      3,   1,       t_bits_comunes},
    {0x800263a8u, "lista_buscar",      3,   1,       t_lista_buscar},
    {0x80024630u, "limitar",           2,   1,       t_limitar},
    {0x80026460u, "nodo_meter",        2,   1,       t_nodo_meter},
    {0x80043dc4u, "personaje_evento",  2,   0,       t_personaje_evento},
    {0x8008a0e8u, "golpe_nuevo",       0,   1,       t_golpe_nuevo},
    {0x8008a198u, "golpe_quitar",      2,   0,       t_golpe_quitar},
    {0x8008a1d0u, "golpes_paso",       0,   0,       t_golpes_paso},
    {0x8008d5f8u, "personaje_matar",   1,   0,       t_personaje_matar},
    {0x8008dc04u, "balazo",            5,   0,       t_balazo},
    {0x8008ccc0u, "balazo_llega",      1,   0,       t_balazo_llega},
    {0x8008bae0u, "dano_aplicar",      8,   0,       t_dano_aplicar},
};
static const int sf3_tabla_n = (int)(sizeof sf3_tabla / sizeof sf3_tabla[0]);
