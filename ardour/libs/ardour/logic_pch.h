/* OpenLogic: what nearly all the library includes, compiled only once (tools/logic_pch.py).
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

#include "pbd/xml++.h"
#include "ardour/audioengine.h"
#include "ardour/region_factory.h"
#include "ardour/route.h"
#include "ardour/session.h"
