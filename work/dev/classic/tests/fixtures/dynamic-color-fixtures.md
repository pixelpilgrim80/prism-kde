# Fixture DynamicColor 3E

`dynamic-color-host-java.txt`: 672 righe `id argb_unsigned`, un solo ruolo `primary_palette_key_color`. Ordinamento deterministico definito in `tests/dynamic_color_test.cpp`: otto varianti (Content/CMF escluse), tre spec richieste, Light/Dark, sette livelli −2/−1/−0.5/0/0.5/1/2.5, PHONE/WATCH; seed #FF1B6EF3 e policy as_supplied. Gli attesi sono stati acquisiti dal dump C++ e poi verificati esattamente contro il replay Java host ristretto; non sono output Android reale.

Il replay `tests/dynamic_color_reference.py` passa hue/chroma/key tone del dump C++ al Java. Il key tone della palette Java viene sostituito con quello ricevuto per isolare il resolver. Non si dichiara una ricostruzione indipendente end-to-end di DynamicScheme: la generazione delle palette ha il differenziale separato3D.

Le lambda palette/tone dei case13/14 vengono estratte dal sorgente originale. Il costruttore del ruolo è assemblato nel harness coerentemente con il supplier MaterialDynamicColors; Builder e supplier completi non sono eseguiti. getTone conserva solo il ramo originale di ritorno anticipato per assenza di background e rifiuta esplicitamente pair/background. getHct2021/2025 e getArgb/getTone di DynamicColor sono estratti dai metodi originali. ColorSpecs usa il dispatch originale; enum e contenitore schema sono stub di dati. ColorSpec2026 temporaneo eredita2025, coerente con l'assenza di override getTone/getHct nel recuperato. Nessun ramo background/pair viene sostituito con matematica alternativa.

La catena numerica host è quella qualificata3D: forward e TonalPalette recuperati, nested KeyColor reso static per compilazione, Hct.from delegato al solver host ricostruito v18.26. Il campo tone di Hct è mutabile solo nel contenitore temporaneo per il key tone condiviso. Nessuna modifica ai riferimenti originali.

ContrastCurve è compilata integralmente dal recuperato insieme a MathUtils. 872 confronti esatti dei bit: quattro curve crescenti/decrescenti, livelli canonici, nextafter su entrambi i lati di −1/0/0.5/1, signed zero e200 livelli pseudocasuali deterministici per curva. Nessuna tolleranza.

`dynamic-color-sources.sha256` fissa i sorgenti consultati e quelli eseguiti, relativi a `MONET_ANDROID_ANALYSIS_DIR`. Il runner verifica tutti gli hash prima e dopo l'esecuzione; nessun download o scrittura in Googlebook Recovery. La fixture offline viene controllata dal test `dynamic_color.role` anche senza JDK/fonti esterne.
