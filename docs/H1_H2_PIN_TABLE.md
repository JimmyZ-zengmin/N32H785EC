# H1 / H2 pin table

Generated from the EasyEDA netlist (`99_原始导出/netlist.json`) on 2026-12-09.
Every pin of both 2x39 headers, with the MCU pin it reaches, the series
passives on the way, and whether it is an ESC pin or an RC-filtered net.

Classification:

| class | meaning |
|---|---|
| `direct` | net goes straight from MCU to header |
| `RC/R` | goes through a series resistor (R column shows which) |
| `RCnet` | that MCU pin also has the 100R + 1nF RC on the board |
| `ESC` | used by the on-chip EtherCAT ESC, do not repurpose |
| `POWER` | 3V3 / 5V / GND |
| `unresolved` | could not trace |

Regenerate with `tools/ecat_mgmt/extract_headers.py`.

```
==================================================================================
H1   78 pins
==================================================================================
pin  net            mcu        via      class
1    PJ8            PJ8                 direct
2    PJ9            PJ9                 direct
3    GND            -          -        POWER
4    GND            -          -        POWER
5    PJ6            PJ6                 direct
6    PJ7            PJ7                 direct
7    GND            -          -        POWER
8    GND            -          -        POWER
9    PK0            PK0                 direct
10   PK1            PK1                 direct
11   GND            -          -        POWER
12   PI1            PI1                 direct
13   PH10           PH10                direct
14   PH11           PH11                direct
15   Host5V         -          -        POWER
16   GND            -          -        POWER
17   $1N3765        PC4        R2       RC/R/RCnet
18   $1N3772        PC5        R10      RC/R
19   $1N3763        PI15       R1       RC/R/RCnet
20   GND            -          -        POWER
21   PJ1            PJ1                 direct
22   PJ2            PJ2                 direct
23   GND            -          -        POWER
24   GND            -          -        POWER
25   PJ3            PJ3                 direct
26   PJ4            PJ4                 direct
27   GND            -          -        POWER
28   GND            -          -        POWER
29   PJ12           PJ12                direct
30   PJ13           PJ13                direct
31   GND            -          -        POWER
32   PJ5            PJ5                 direct
33   PF0            PF0                 direct
34   PF7            PF7                 direct
35   Host5V         -          -        POWER
36   GND            -          -        POWER
37   $1N3841        PA2        R12      RC/R/RCnet
38   $1N3852        PA3        R25      RC/R
39   $1N3843        PF10       R24      RC/R/RCnet
40   GND            -          -        POWER
41   PE9            PE9                 direct
42   PE8            PE8                 direct
43   GND            -          -        POWER
44   GND            -          -        POWER
45   PE11           PE11                direct
46   PE10           PE10                direct
47   GND            -          -        POWER
48   GND            -          -        POWER
49   PE13           PE13                direct
50   PE12           PE12                direct
51   GND            -          -        POWER
52   PK2            PK2                 direct
53   PK4            PK4                 direct
54   PK5            PK5                 direct
55   Host5V         -          -        POWER
56   GND            -          -        POWER
57   $1N3816        PC0        R58      RC/R/RCnet
58   $1N3830        PC1        R55      RC/R
59   $1N3814        PC2        R54      RC/R/RCnet
60   GND            -          -        POWER
61   GND            -          -        POWER
62   GND            -          -        POWER
63   Host5V         -          -        POWER
64   3V3            -          -        POWER
65   3V3            -          -        POWER
66   GND            -          -        POWER
67   PA4            PA4                 direct
68   GND            -          -        POWER
69   PA5            PA5                 direct
70   GND            -          -        POWER
71   $1N3163        PF3        R52      RC/R/RCnet
72   GND            -          -        POWER
73   $1N3165        PF5        R47      RC/R/RCnet
74   GND            -          -        POWER
75   PH8            PH8                 direct
76   GND            -          -        POWER
77   $1N3167        PF2        R46      RC/R/RCnet
78   GND            -          -        POWER

==================================================================================
H2   78 pins
==================================================================================
pin  net            mcu        via      class
1    GND            -          -        POWER
2    GND            -          -        POWER
3    PA6            PA6                 direct
4    PA7            PA7                 direct
5    $1N3900        PF12       R86      RC/R
6    PG0            PG0                 direct
7    PG1            PG1                 direct
8    $1N3919        PF13       R87      RC/R
9    PH9            PH9                 direct
10   GND            -          -        POWER
11   PE1            PE1                 direct
12   PE0            PE0                 direct
13   GND            -          -        POWER
14   PI0            PI0                 direct
15   GND            -          -        POWER
16   GND            -          -        POWER
17   PI3            PI3                 direct
18   PI2            PI2                 direct
19   PG7            PG7                 direct
20   PG8            PG8                 direct
21   PI9            PI9                 direct
22   PI10           PI10                direct
23   PJ11           PJ11                direct
24   PD10           PD10                direct
25   3V3            -          -        POWER
26   GND            -          -        POWER
27   GND            -          -        POWER
28   GND            -          -        POWER
29   PA15           PA15                direct
30   PA8            PA8                 direct
31   PC9            PC9                 direct
32   GND            -          -        POWER
33   PD15           PD15                direct
34   PD14           PD14                direct
35   $1N3291        PH3        R5       RC/R
36   $1N3285        PH2        R88      RC/R
37   PD4            PD4                 direct
38   PH14           PH14                direct
39   GND            -          -        POWER
40   3V3            -          -        POWER
41   PD2            PD2                 direct
42   $1N3274        PF11       R85      RC/R
43   PK6            PK6                 direct
44   PJ14           PJ14                direct
45   GND            -          -        POWER
46   GND            -          -        POWER
47   PJ15           PJ15                direct
48   PK7            PK7                 direct
49   PK3            PK3                 direct
50   PJ10           PJ10                direct
51   PB4            PB4                 direct
52   PI5            PI5                 direct
53   PD7            PD7                 direct
54   PI7            PI7                 direct
55   PI6            PI6                 direct
56   GND            -          -        POWER
57   $1N3278        PC8        R60      RC/R
58   $1N3280        PC12       R84      RC/R
59   $1N3277        PC11       R51      RC/R
60   $1N3279        PC10       R61      RC/R
61   3V3            -          -        POWER
62   3V3            -          -        POWER
63   GND            -          -        POWER
64   GND            -          -        POWER
65   PD5            PD5                 direct
66   PD6            PD6                 direct
67   PG12           PG12                direct
68   PG11           PG11                direct
69   PG9            PG9                 direct
70   PG10           PG10                direct
71   GND            -          -        POWER
72   PD1            PD1                 direct
73   PD0            PD0                 direct
74   3V3            -          -        POWER
75   PB9            PB9                 direct
76   PB8            PB8                 direct
77   Host5V         -          -        POWER
78   Host5V         -          -        POWER
```
