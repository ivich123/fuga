# Fuga: reglas de la v0

Cada regla tiene un identificador que aparece entre corchetes en el diagnóstico,
igual que los avisos de clang:

```
quintas.fuga:6:15: warning: parallel fifths between soprano and bass [parallel-fifths]
```

Formato: `<fichero>:<línea>:<columna>: <error|warning>: <mensaje> [<id-regla>]`

---

## `bar-length` (error)

La suma de duraciones de cada compás debe coincidir con la indicación de compás.
En `time 4/4`, un compás debe sumar exactamente 4 negras. Se comprueban todos los
compases, incluido el último (en la v0 no hay anacrusa).

## `range` (warning)

Cada nota debe estar dentro del rango de su voz. Rangos de la v0 (coral SATB):

| Voz       | Rango    |
|-----------|----------|
| `soprano` | C4 – A5  |
| `alto`    | F3 – D5  |
| `tenor`   | C3 – A4  |
| `bass`    | E2 – D4  |

Las voces con otros nombres no tienen rango y no se comprueban.

## `parallel-fifths` (warning)

Dos voces forman una quinta justa (7 semitonos, también compuesta: 19, 31…)
en un instante, **ambas se mueven**, y en el siguiente instante vuelven a formar
una quinta justa. Si una de las dos voces se queda quieta, no cuenta.

Ejemplo: bajo A2→G2, soprano E5→D5.

## `parallel-octaves` (warning)

Igual que la anterior, pero con octavas y unísonos (0, 12, 24… semitonos).

---

## Notas de implementación

- Las comprobaciones de voces se hacen sobre **cortes verticales**: la lista de
  instantes en que empieza alguna nota, con la nota que suena en cada voz.
- La v0 compara semitonos. Más adelante conviene usar intervalos con nombre
  (para distinguir, por ejemplo, una quinta justa de una sexta disminuida).

## Ideas para después

`hidden-octaves`, `voice-crossing`, `spacing` (más de una octava entre voces
superiores), `leading-tone` (la sensible debe resolver), `large-leap`.
