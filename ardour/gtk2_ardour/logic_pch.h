/* OpenLogic: what nearly all the interface includes, compiled only once (tools/logic_pch.py).
 * Only headers that change little: each change compiles everything again.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <glibmm.h>
#include <pangomm.h>
#include <cairomm/cairomm.h>
#include <sigc++/bind.h>
#include <ytkmm/ytkmm.h>

#include "ardour/session.h"

#include "ardour_ui.h"
#include "public_editor.h"
#include "region_view.h"
#include "mixer_ui.h"
