// Lo que tiene que dar cada efecto: ficha, parámetros, sonido y ventana.
#pragma once
#include "lienzo.hpp"
#include <atomic>
#include <memory>

namespace ol {

enum class Escala { Lineal, Log, Pasos };

struct Param {
	const char* nombre;
	const char* unidad;
	double min, max, def;
	Escala escala = Escala::Lineal;
	int decimales = 1;
	std::vector<const char*> pasos = {}; // nombres, con Escala::Pasos
	double curva = 1;                    // exponente del recorrido, con Escala::Lineal
	std::vector<double> puntos = {};     // valores a distancias iguales del recorrido; manda sobre lo anterior

	double a_valor (double n) const
	{
		n = std::clamp (n, 0., 1.);
		if (!puntos.empty ()) {
			const double k = n * (puntos.size () - 1);
			const int i = std::min ((int) k, (int) puntos.size () - 2);
			return puntos[i] + (puntos[i + 1] - puntos[i]) * (k - i);
		}
		if (escala == Escala::Log) return min * std::pow (max / min, n);
		if (escala == Escala::Pasos) return min + std::round (n * (max - min));
		return min + (max - min) * (curva == 1 ? n : std::pow (n, curva));
	}
	double a_normal (double v) const
	{
		v = std::clamp (v, min, max);
		if (max <= min) return 0;
		if (!puntos.empty ()) {
			size_t i = 0;
			while (i + 2 < puntos.size () && v > puntos[i + 1]) i++;
			return (i + (v - puntos[i]) / (puntos[i + 1] - puntos[i])) / (puntos.size () - 1);
		}
		if (escala == Escala::Log) return std::log (v / min) / std::log (max / min);
		double n = (v - min) / (max - min);
		return curva == 1 ? n : std::pow (n, 1 / curva);
	}
	std::string texto (double v, bool con_unidad = true) const
	{
		if (escala == Escala::Pasos && !pasos.empty ()) return pasos[std::clamp ((int) std::lround (v - min), 0, (int) pasos.size () - 1)];
		char b[64];
		snprintf (b, sizeof b, "%.*f", decimales, v);
		if (!strncmp (b, "-0", 2) && std::strtod (b, nullptr) == 0) memmove (b, b + 1, strlen (b));
		return std::string (b) + (con_unidad && *unidad ? std::string (" ") + unidad : "");
	}
};

struct Ficha {
	const char* nombre;
	const char* categoria; // subcategorías de VST3
	uint32_t uid[4];
	int ancho, alto;
	bool lateral; // entrada de Side Chain
};

/** Nota que el efecto manda al anfitrión; cuando, en muestras desde el principio de lo que se está procesando. */
struct Nota { int cuando, nota; float fuerza; bool suena; };

/** Zona de la ventana que mueve un parámetro. La registra pintar (). */
struct Zona {
	enum Tipo { Perilla, Horizontal, Vertical, Boton, Opcion, Menu, Plano, Raton, Accion, Guardar } tipo;
	int param; // en Raton y Accion, un número que elige el efecto
	float x, y, w, h;
	double valor = 0;     // Opcion: el que pone
	float recorrido = 200; // píxeles de extremo a extremo; negativo, al revés
	int param2 = -1;       // Plano: el que sube y baja; param va de lado
	float recorrido2 = 200;
};

class Efecto {
public:
	virtual ~Efecto () {}
	virtual const Ficha& ficha () const = 0;
	virtual const std::vector<Param>& params () const = 0;
	virtual void preparar (double sr) = 0;
	virtual void limpiar () {}
	/** Dos canales siempre; con una pista mono los dos llevan lo mismo. lateral puede ser nulo. */
	virtual void procesar (const float* const* in, float* const* out, const float* const* lateral, int n) = 0;
	virtual int latencia () const { return 0; }
	/** Segundos que sigue sonando cuando ya no entra nada. */
	virtual double cola () const { return 0; }
	virtual void pintar (Lienzo& l) = 0;
	/** Falso si la ventana solo cambia cuando se mueve un parámetro: entonces no se repinta sin motivo. */
	virtual bool animado () const { return true; }

	/** Lo que haya que guardar además de los parámetros. */
	virtual void guardar (std::vector<uint8_t>&) const {}
	virtual void cargar (const uint8_t*, size_t) {}
	/** Al mover el usuario el parámetro i: otros que cambian con él. */
	virtual std::vector<std::pair<int, double>> seguir (int) { return {}; }
	/** Zona Raton. fase: 0 pulsa, 1 arrastra, 2 suelta. */
	virtual void raton (int, int fase, float x, float y, bool mayus, bool alt) { (void) fase; (void) x; (void) y; (void) mayus; (void) alt; }
	/** Parámetros que raton () o seguir () quieren mover: la ventana los pasa al anfitrión y vacía la lista. */
	std::vector<std::pair<int, double>> mandar;
	/** Zona Accion: líneas de su menú. accion () dice si esa línea necesita un archivo de audio, que llega por audio (). */
	virtual std::vector<const char*> acciones (int) { return {}; }
	virtual bool accion (int, int) { return false; }
	/** Audio elegido o soltado sobre una zona Accion; archivo lleva su nombre. */
	std::string archivo;
	virtual void audio (int, const std::vector<float>*, double) {}
	/** Zona Guardar: pide un nombre de archivo, que llega por destino () en UTF-8. extension () es la suya. */
	virtual const char* extension () const { return ""; }
	virtual void destino (int, const std::string&) {}

	/** Nombre de la entrada lateral. */
	virtual const char* lateral_nombre () const { return "Side Chain"; }
	/** Si hay una segunda salida estéreo. procesar () la llena en envia, que llega a cero. */
	virtual bool envio () const { return false; }
	float* envia[2] = {};
	/** Si el efecto toca notas. procesar () las añade a notas. */
	virtual bool da_notas () const { return false; }
	std::vector<Nota> notas;

	void iniciar ()
	{
		_v.reset (new std::atomic<double>[params ().size ()]);
		for (size_t i = 0; i < params ().size (); i++) _v[i] = params ()[i].def;
	}
	double val (int i) const { return _v[i].load (std::memory_order_relaxed); }
	void pon (int i, double v)
	{
		v = std::clamp (v, params ()[i].min, params ()[i].max);
		if (_v[i].exchange (v, std::memory_order_relaxed) != v) cambios.fetch_add (1, std::memory_order_relaxed);
	}
	std::atomic<uint32_t> cambios { 0 };

	/** La canción, según el anfitrión: negras por minuto, posición en negras al empezar el bloque, y si suena. */
	std::atomic<double> tempo { 120 }, posicion { 0 };
	std::atomic<bool> suena { false };

	std::vector<Zona> zonas;

private:
	std::unique_ptr<std::atomic<double>[]> _v;
};

/** La define cada efecto en su .cpp. */
std::unique_ptr<Efecto> crear_efecto ();
const Fuente& fuente_comun ();

inline double db (double d) { return std::pow (10., d / 20); }
inline double a_db (double x) { return 20 * std::log10 (std::max (std::fabs (x), 1e-9)); }

} // namespace ol
