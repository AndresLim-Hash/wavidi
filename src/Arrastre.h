// Arrastrar un archivo desde la ventana a otro programa.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Arrastre
{
    /** Sigue al ratón con el archivo hasta que se suelta. alAcabar llega siempre, en el hilo de la interfaz.

        No se usa el de JUCE: arrastra desde otro hilo sin compartir la entrada con el de la ventana, y según el momento Windows
        no le avisa del ratón. Entonces no suelta nada, se queda esperando y no se puede volver a arrastrar hasta reiniciar el DAW. */
    void llevar (const juce::File&, std::function<void()> alAcabar);

    /** Solo para las pruebas: empieza aunque el botón ya esté suelto y nunca suelta el archivo. */
    void llevarTarde (const juce::File&, std::function<void()> alAcabar);
}
