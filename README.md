# Emisiones conducidas y radiadas de un PEBB bidireccional

Material que acompaña la tesis de Juan José Vásquez Polania, Universidad de los Andes. Reúne las exportaciones originales del R&S ESR-7, el análisis de las tres estrategias de modulación y una guía para repetir los montajes de preconformidad con CISPR 11. El PEBB se ensayó en reductor y elevador con 25 V de entrada, una consigna nominal del 20 % y una carga de 50 Ω.

## Por dónde empezar

- **Para preparar una sesión**, abra [la guía de ensayos](guia/Guia_de_ensayos_PEBB.pdf). Incluye el recorrido por la cámara y los menús del receptor. Copie las plantillas antes de rellenarlas.
- **Para rastrear una cifra de la tesis**, empiece por `datos/inventario_DAT.csv` o `datos/pares_finales.csv` y siga la ruta al archivo del ESR-7.
- **Para repetir el análisis**, descargue los archivos de la versión citada en la tesis, descomprima el repositorio y conserve intacto `datos/originales_esr7.zip`. Desde la carpeta que contiene este README, ejecute los comandos siguientes con Python 3.12.

```sh
python -m pip install -r requirements.txt
python analisis/reanalizar.py
python analisis/espectro_logico.py
```

El primer programa de análisis reconstruye nueve tablas CSV en `datos/` y cuatro figuras de resultados en PDF y PNG en `figuras/`. El segundo genera el espectro de las órdenes lógicas junto al script. `requirements.txt` identifica las versiones utilizadas en la verificación.

## Plantillas para nuevas campañas

| Plantilla | Cómo usarla |
| --- | --- |
| [Bitácora de adquisiciones](guia/bitacora_sesion.csv) | Una fila por adquisición. Registre el punto de operación real, el estado del equipo, los ajustes del receptor y las rutas de los archivos guardados. |
| [Recorrido de 32 geometrías](guia/plan_radiadas_32.csv) | Copie una matriz por sesión, modo, antena, estrategia y repetición. Están precargados polarización, ángulo, altura y el estado inicial «pendiente». |
| [Recorrido de entradas de red](guia/plan_conducidas.csv) | Copie las cuatro condiciones por sesión, modo, estrategia y repetición. El campo «alimentación» identifica la fuente cuya entrada AC se conecta a la ENV216. |

Estas plantillas se refieren a campañas futuras. En ellas se usa el punto y coma como separador y UTF-8 con marca de codificación para abrirlas en Excel. Para una condición recorrida, indique por separado si se guardó PK, si se ejecutó la medición final y si su lista quedó vacía. Un cero en número de lecturas requiere una lista final guardada y vacía. Si falta el archivo, deje ese conteo vacío. Conserve las mediciones de cada sesión bajo su propio identificador.

El texto, la foto y los planos usados en la guía están en esa misma carpeta. Para compilar su PDF de manera independiente, abra `guia/Guia_de_ensayos_PEBB.tex` como documento principal y ejecute pdfLaTeX dos veces desde `guia/`.

## Programas de modulación

La carpeta `firmware/` conserva los dos programas de espectro ensanchado recibidos y una transcripción del PWM convencional que reproduce la configuración compartida por el autor. Permiten consultar la temporización de TIM1. Para recompilar o programar una placa se necesitan también el proyecto STM32Cube correspondiente y sus dependencias.

## Cómo localizar una lectura

| Archivo en datos/ | Contenido |
| --- | --- |
| originales_esr7.zip | 434 exportaciones del receptor, con sus nombres originales. |
| inventario_DAT.csv | Ruta del archivo, ajustes, fecha, modo, puerto, polarización, corrección y criterio de inclusión. |
| lecturas_finales_originales.csv | 8192 lecturas finales, con la ruta de origen, el detector y el exceso firmado respecto al límite. |
| cobertura.csv | Geometrías recorridas en las tres series realizadas, exportación de PK y lista final, elegibilidad e intersección común. |
| resumen_PK.csv y detalle_PK.csv | Medianas de diferencias emparejadas, conversiones a porcentaje de amplitud, percentiles y máximos en bandas críticas. |
| sensibilidad_fondo_bandas.csv | Medianas por banda y por separación respecto al fondo cuando existe. |
| finales_analisis.csv | Lecturas del análisis principal y correspondencia con el PK de la exploración. |
| pares_finales.csv | Coincidencias exactas con PWM en frecuencia, detector y configuración. |
| extremos_finales.csv | Mayor exceso observado por configuración y detector y conteos de las listas seleccionadas. |

Un registro con «Registro diagnóstico con limitación de corriente» documenta un estado eléctrico diferente del de PWM. El filtro de polarización utiliza el campo Transducer de los archivos radiados. Una posición sin exportación no proporciona nivel ni margen. En reductor se ensayó la banda log-periódica. Los CSV se guardan en UTF-8, con coma como delimitador y punto decimal.

Los identificadores BASE, COD 1 y COD 2 de las exportaciones originales corresponden a PWM convencional, RCFMFD y RCFRPPMFD con RLL. Una ruta que contiene ASCII identifica habitualmente la exploración. Para distinguir el tipo de archivo, el programa lee la cabecera del receptor.

## Documentación física

esquemas/ conserva el plano suministrado para las tarjetas de accionamiento y la fotografía de la bobina con identificación EPCOS. La numeración y las funciones de los pines del componente 1ED3321MC12N en la figura redibujada de la tesis siguen su ficha técnica.

SHA-256 de `datos/originales_esr7.zip`

    34c8c629a6cc12051b99119fe73aa6045652bd93e4a2f426c7a3a4e86a385d98
