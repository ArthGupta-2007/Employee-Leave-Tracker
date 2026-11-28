#ifndef ROUTES_H
#define ROUTES_H

#include "httplib.h"

namespace Routes {
    void registerRoutes(httplib::Server& svr);
}

#endif // ROUTES_H
