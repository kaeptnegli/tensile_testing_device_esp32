#include "evaluation.h"
#include <cmath>
#include <algorithm>
#include <vector>

bool evaluate(
    const Sample* s,
    int n,
    float L0,
    float PROBE_AREA,
    float KM,
    float& E
) {
    if (n < 10 || L0 <= 0 || PROBE_AREA <= 0 || KM <= 0)
    return false;

    // Dehnung und Spannung
    auto x = [&](int i) {
        return double(s[i].travel) * KM / L0;
    };

    auto y = [&](int i) {
    return (double(s[i].force) - s[0].force) / PROBE_AREA;
    };

    std::vector<double> r(n);

    double m = 0, b = 0, delta = 0;
    bool converged = false;

    // Huber-Regression
    for (int k = 0; k < 31; ++k) {

        double sw = 0, sx = 0, sy = 0;
        double sxx = 0, sxy = 0;

        for (int i = 0; i < n; ++i) {

            double a = x(i);
            double c = y(i);

            double e = std::abs(c - m*a - b);

            double w =
                (k == 0 || e <= delta)
                ? 1 : delta/e;

            sw  += w;
            sx  += w*a;
            sy  += w*c;
            sxx += w*a*a;
            sxy += w*a*c;
        }

        double d = sxx - sx*sx/sw;

        if (!(d > 1e-20))
            return false;

        double nm = (sxy - sx*sy/sw)/d;
        double nb = (sy - nm*sx)/sw;

        // Huber-Grenzwert bestimmen
        if (k == 0) {

            for (int i = 0; i < n; ++i)
                r[i] = y(i) - nm*x(i) - nb;

            std::sort(r.begin(), r.end());

            double med = r[n/2];

            for (auto& v : r)
                v = std::abs(v - med);

            std::sort(r.begin(), r.end());

            delta = std::max(
                0.01,
                1.345 * 1.4826 * r[n/2]
            );

        } else if (
            std::abs(nm-m) <=
            1e-4*std::max(1.0, std::abs(m))
            &&
            std::abs(nb-b) <= 1e-4*delta
        ) {
            converged = true;
        }

        m = nm;
        b = nb;

        if (converged)
            break;
    }

    E = m;

    return converged
        && std::isfinite(m)
        && m > 0;
} 