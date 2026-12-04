#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <string>
#include <fstream>
#include <algorithm>
#include <iostream>
#include <mpfr.h>
#include <thread>
#include <mutex>
#include <chrono>

using std::vector;
using std::string;
using std::min;

const double PI = 3.14159265358979323846;
const mpfr_prec_t MPFR_BITS = 1000;

const int TARGET_W = 2160;
const int TARGET_H = 2160;
const int SCALE = 8;
const int RAW_W = TARGET_W * SCALE;
const int RAW_H = TARGET_H * SCALE;
const int MAX_ITER = 500000;
const double ESCAPE_RADIUS_SQUARED = 500000.0;
const int REF_SIZE = MAX_ITER + 200;

#pragma pack(push, 1)
struct BMPHeader {
    uint16_t type{0x4D42};
    uint32_t size{0};
    uint16_t reserved1{0};
    uint16_t reserved2{0};
    uint32_t offBits{54};
    uint32_t structSize{40};
    int32_t  width{0};
    int32_t  height{0};
    uint16_t planes{1};
    uint16_t bitCount{24};
    uint32_t compression{0};
    uint32_t sizeImage{0};
    int32_t  xpelsPerMeter{2834};
    int32_t  ypelsPerMeter{2834};
    uint32_t clrUsed{0};
    uint32_t clrImportant{0};
};
#pragma pack(pop)

struct ComplexDouble {
    double re;
    double im;
};

void save_bmp(const string& filename, const vector<uint8_t>& data, int w, int h) {
    int rowSize = (w * 3 + 3) & ~3;
    BMPHeader header;
    header.width = w;
    header.height = h;
    header.sizeImage = rowSize * h;
    header.size = header.sizeImage + 54;
    
    std::ofstream f(filename, std::ios::binary);
    if (f.is_open()) {
        f.write(reinterpret_cast<char*>(&header), 54);
        f.write(reinterpret_cast<const char*>(data.data()), data.size());
        f.close();
    }
}

int main() {
    auto startTimePoint = std::chrono::high_resolution_clock::now();

    std::fprintf(stderr, "Cleaning old frames...\n");
    for (int i = 0; i < 255; ++i) {
        char filename[64];
        std::snprintf(filename, sizeof(filename), "Mandelbrot%03d.bmp", i);
        std::remove(filename);
    }

    string absc_str, ordi_str, size_str;
    int choice = 1;
    std::printf("Select (1-9) or create a Mandelbrot (0): ");
    if (!(std::cin >> choice)) choice = 1;

    switch (choice) {
        case 1: absc_str = "-1.74919762896578937419423768162729211653261585574161734756645570271259437106847945278504682550816934045282325615313706"; 
                ordi_str = "-0.0000004253077715244042272585501215924940115095651514128365051648578746521975467051762910002043554114332125868777767"; 
                size_str = "1.34e-113"; break;
        case 2: absc_str = "-0.843233764530751513324611730003844788663891317894291476942";
                ordi_str = "0.223818041558069959139898295480311440395574821870538878074";
                size_str = "2.66e-52"; break;
        case 3: absc_str = "-0.12702288604303376058504940552835636145639339878096842408417373730142";
                ordi_str = "-0.98728474138900681012772182210671973643707041031463043446236865072278";
                size_str = "6.18e-64"; break;
        case 4: absc_str = "-1.028457781372052547774824579171003431968291180173"; 
                ordi_str = "0.361463930751890432883338309925137437795829478445"; 
                size_str = "1.54e-44"; break;
        case 5: absc_str = "-0.15442839513456910831154037876308585555456272675929093923317736690951731706018"; 
                ordi_str = "-1.03085800899712293654735752953096561393078350295040719413811301714488479775376"; 
                size_str = "6.69e-70"; break;
        case 6: absc_str = "-1.74994586497557459407526067070056751381831316047338915106921726371136286375"; 
                ordi_str = "-0.00000008520885396046443347319097254729494707689652166633384350446916846"; 
                size_str = "2.76e-67"; break;
        case 7: absc_str = "-1.768734266427178735337849504695613297946494032527666292312769508676679575046087006188446"; 
                ordi_str = "-0.002008246336654891835199759666252538248655744929468663849355283252270560968554332442648"; 
                size_str = "3.6e-82"; break;
        case 8: absc_str = "-1.7684538941684279965672180902693633805524885391481728037381829239312684040868602418851364617696621297501116153932475975042197615101826952900630450552523246829147523794234324149620578050685312315"; 
                ordi_str = "-0.001976777233184135822412046752535357155984939730818282953557060957214685953353695374627966510869788729724534731426418901577585510105850055875080404252098443136091208998361862693990596739274884"; 
                size_str = "5.5e-178"; break;
        case 9: absc_str = "-1.791959621773670199982760290285134234720014667536718700097404243921192099290972859161932776655100830775456601605748473596722"; 
                ordi_str = "-0.000000023312033691689496911167858499844017387094859770101206660096067118261881158755536315752503308095675592884423100285669"; 
                size_str = "3.44e-119"; break;
        case 0:
        {
            std::ifstream ff("Mandelbrot.txt");
            if (!ff.is_open()) {
                std::fprintf(stderr, "Error: Mandelbrot.txt not found!\n");
                return 1;
            }
            vector<string> lines;
            string line;
            while (std::getline(ff, line)) {
                if (!line.empty()) lines.push_back(line);
                if (lines.size() == 3) break;
            }
            ff.close();
            if (lines.size() == 3) {
                absc_str = lines[0];
                ordi_str = lines[1];
                size_str = lines[2];
            } else {
                std::fprintf(stderr, "Error: Mandelbrot.txt has invalid format!\n");
                return 1;
            }
            break;
        }
    }
	
    std::fprintf(stderr, "Step 1: Calculating Reference Orbit using MPFR...\n");
    vector<uint8_t> iterMap(static_cast<size_t>(RAW_W) * RAW_H);
    mpfr_t rx, ry, zr, zi, zr2, zi2, tmp, sz, st;
    mpfr_inits2(MPFR_BITS, rx, ry, zr, zi, zr2, zi2, tmp, sz, st, nullptr);
    mpfr_set_str(rx, absc_str.c_str(), 10, MPFR_RNDN);
    mpfr_set_str(ry, ordi_str.c_str(), 10, MPFR_RNDN);
    mpfr_set_str(sz, size_str.c_str(), 10, MPFR_RNDN);
    mpfr_div_ui(st, sz, RAW_W, MPFR_RNDN);
    double step_d = mpfr_get_d(st, MPFR_RNDN);
    double ref_rec_d = mpfr_get_d(rx, MPFR_RNDN);
    double ref_imc_d = mpfr_get_d(ry, MPFR_RNDN);
    vector<ComplexDouble> ref_orbit_double;
    ref_orbit_double.reserve(REF_SIZE);
    mpfr_set_ui(zr, 0, MPFR_RNDN);
    mpfr_set_ui(zi, 0, MPFR_RNDN);
    mpfr_set_ui(zr2, 0, MPFR_RNDN);
    mpfr_set_ui(zi2, 0, MPFR_RNDN);
    uint32_t ref_i = 0;

    while (ref_i < REF_SIZE - 1) {
        ComplexDouble z{mpfr_get_d(zr, MPFR_RNDN), mpfr_get_d(zi, MPFR_RNDN)};
        ref_orbit_double.push_back(z);
        mpfr_mul(tmp, zr, zi, MPFR_RNDN);
        mpfr_mul_ui(zi, tmp, 2, MPFR_RNDN);
        mpfr_add(zi, zi, ry, MPFR_RNDN);
        mpfr_sub(zr, zr2, zi2, MPFR_RNDN);
        mpfr_add(zr, zr, rx, MPFR_RNDN);
        mpfr_mul(zr2, zr, zr, MPFR_RNDN);
        mpfr_mul(zi2, zi, zi, MPFR_RNDN);

        mpfr_add(tmp, zr2, zi2, MPFR_RNDN);
        if (mpfr_cmp_d(tmp, ESCAPE_RADIUS_SQUARED) >= 0) { 
            break;
        }
        ref_i++;
    }
    ref_orbit_double.push_back({mpfr_get_d(zr, MPFR_RNDN), mpfr_get_d(zi, MPFR_RNDN)});
    uint32_t max_valid_ref_iter = static_cast<uint32_t>(ref_orbit_double.size());

    double limit_epsilon_squared;
    mpfr_exp_t current_binary_exp = mpfr_get_exp(st);
    limit_epsilon_squared = 1e-30;

    mpfr_clears(rx, ry, zr, zi, zr2, zi2, tmp, sz, st, nullptr);

    std::fprintf(stderr, "Precomputing skip100 matrices...\n");
    vector<ComplexDouble> coeff_A(REF_SIZE, {1.0, 0.0});
    vector<ComplexDouble> coeff_B(REF_SIZE, {0.0, 0.0});
    vector<double> rad_R(REF_SIZE, 2.0);

    vector<double> aS_squared(REF_SIZE, 0.0);
    for (size_t i = 0; i < max_valid_ref_iter; ++i) {
        double r2 = ref_orbit_double[i].re * ref_orbit_double[i].re + ref_orbit_double[i].im * ref_orbit_double[i].im;
        aS_squared[i] = (r2 < ESCAPE_RADIUS_SQUARED) ? r2 : 0.0;
    }

    const int loop_limit = std::min(static_cast<int>(MAX_ITER), static_cast<int>(max_valid_ref_iter) - 105);

    unsigned int numThreads = std::thread::hardware_concurrency();
    if (numThreads == 0) numThreads = 4;

    {
        std::atomic<int> current_bla_i{0};
        std::vector<std::thread> bla_workers;
        bla_workers.reserve(numThreads);

        for (unsigned int t = 0; t < numThreads; ++t) {
            bla_workers.emplace_back([&]() {
                while (true) {
                    int i = current_bla_i++;
                    if (i >= loop_limit) break;

                    double min_r2 = ESCAPE_RADIUS_SQUARED;
                    for (int k = 0; k < 100; ++k) {
                        if (i + k >= (int)max_valid_ref_iter) break;
                        if (aS_squared[i + k] < min_r2) min_r2 = aS_squared[i + k];
                    }
                    rad_R[i] = std::sqrt(min_r2);

                    for (int k = 0; k < 100; ++k) {
                        if (i + k >= (int)max_valid_ref_iter) break;
                        double r_re = ref_orbit_double[i + k].re;
                        double r_im = ref_orbit_double[i + k].im;

                        double next_A_re = 2.0 * (r_re * coeff_A[i].re - r_im * coeff_A[i].im);
                        double next_A_im = 2.0 * (r_re * coeff_A[i].im + r_im * coeff_A[i].re);
                        double next_B_re = 2.0 * (r_re * coeff_B[i].re - r_im * coeff_B[i].im) + 1.0;
                        double next_B_im = 2.0 * (r_re * coeff_B[i].im + r_im * coeff_B[i].re);
                        coeff_A[i].re = next_A_re; coeff_A[i].im = next_A_im;
                        coeff_B[i].re = next_B_re; coeff_B[i].im = next_B_im;
                    }
                }
            });
        }
        for (auto &w : bla_workers) {
            if (w.joinable()) w.join();
        }
    }

    std::fprintf(stderr, "Calculating Raw Map (%dx%d) with skip100 and rollback...\n", RAW_W, RAW_H);
    std::atomic<int> linesDone{0};
    const ComplexDouble* ref_ptr = ref_orbit_double.data();
    std::mutex consoleMutex;

    {
        std::atomic<size_t> current_b{0};
        std::vector<std::thread> render_workers;
        render_workers.reserve(numThreads);

        for (unsigned int t = 0; t < numThreads; ++t) {
            render_workers.emplace_back([&]() {
                while (true) {
                    size_t b = current_b++;
                    if (b >= (size_t)RAW_H) break;

                    for (size_t a = 0; a < (size_t)RAW_W; ++a) {
                        double delta_rec = (double)((long long)a - (RAW_W / 2)) * step_d;
                        double delta_imc = (double)((long long)b - (RAW_H / 2)) * step_d;
                        uint32_t index = 0;
                        double delta_re = 0.0;
                        double delta_im = 0.0;
                        double z_re = 0.0;
                        double z_im = 0.0;
                        uint32_t i = 0;
                        bool has_re_based = false;

                        while (i < MAX_ITER) {
                            if ((z_re * z_re + z_im * z_im) >= ESCAPE_RADIUS_SQUARED) {
                                break;
                            }
                            if (index >= max_valid_ref_iter) {
                                if (!has_re_based) {
                                    break;
                                } else {
                                    double ld_cx = ref_rec_d + delta_rec;
                                    double ld_cy = ref_imc_d + delta_imc;
                                    while (i < MAX_ITER && (z_re * z_re + z_im * z_im) < ESCAPE_RADIUS_SQUARED) {
                                        double old_re = z_re;
                                        double old_im = z_im;
                                        z_re = old_re * old_re - old_im * old_im + ld_cx;
                                        z_im = 2.0 * old_re * old_im + ld_cy;
                                        i++;
                                    }
                                    break;
                                }
                            }

                            double eps_abs2 = delta_re * delta_re + delta_im * delta_im;
                            double limit_r2 = limit_epsilon_squared * rad_R[index] * rad_R[index];

                            if (eps_abs2 < limit_r2 && (index + 100 < loop_limit) && (i + 100 < MAX_ITER)) {
                                double backup_deltaRe = delta_re; double backup_deltaIm = delta_im;
                                int backup_refIdx = index;
                                int backup_iter = i;
                                double next_eps_re = (coeff_A[index].re * delta_re - coeff_A[index].im * delta_im) +
                                                     (coeff_B[index].re * delta_rec - coeff_B[index].im * delta_imc);
                                double next_eps_im = (coeff_A[index].re * delta_im + coeff_A[index].im * delta_re) +
                                                     (coeff_B[index].re * delta_imc + coeff_B[index].im * delta_rec);
                                delta_re = next_eps_re;
                                delta_im = next_eps_im;
                                index += 100;
                                i += 100;
                                z_re = ref_ptr[index].re + delta_re;
                                z_im = ref_ptr[index].im + delta_im;
                                if (z_re * z_re + z_im * z_im >= ESCAPE_RADIUS_SQUARED) {
                                    delta_re = backup_deltaRe; delta_im = backup_deltaIm;
                                    index = backup_refIdx;
                                    i = backup_iter;
                                } else {
                                    continue;
                                    }
                            }
                            if ((z_re * z_re + z_im * z_im) < eps_abs2) {
                                index = 0;
                                delta_re = z_re;
                                delta_im = z_im;
                                has_re_based = true;
                            }
                            const double aa = 2.0 * ref_ptr[index].re + delta_re;
                            const double bb = 2.0 * ref_ptr[index].im + delta_im;
                            const double nextDeltaRe = aa * delta_re - bb * delta_im + delta_rec;
                            delta_im = aa * delta_im + bb * delta_re + delta_imc;
                            delta_re = nextDeltaRe;
                            index++;
                            i++;
                            z_re = ref_ptr[index].re + delta_re;
                            z_im = ref_ptr[index].im + delta_im;
                        }
                        int final_t = MAX_ITER - i;
                        iterMap[b * (size_t)RAW_W + a] = (final_t == 0) ? 255 : static_cast<uint8_t>(final_t % 255);
                    }

                    int current_done = ++linesDone;
                    if (current_done % 100 == 0 || current_done == RAW_H) {
                        std::lock_guard<std::mutex> lock(consoleMutex);
                        std::fprintf(stderr, "Progress: %d/%d rows (%.1f%%)\r", current_done, RAW_H, 100.0 * current_done / RAW_H);
                    }
                }
            });
        }
        for (auto &w : render_workers) {
            if (w.joinable()) w.join();
        }
    }

    uint8_t pal[256][3];
    for (int a = 0; a < 255; ++a) {
        pal[a][0] = (uint8_t)std::lround(127.0 + 127.0 * std::cos(2.0 * PI * a / 255.0));
        pal[a][1] = (uint8_t)std::lround(127.0 + 127.0 * std::sin(2.0 * PI * a / 255.0));
        pal[a][2] = (uint8_t)std::lround(127.0 + 127.0 * std::sin(2.0 * PI * a / 255.0));
    }
    pal[255][0] = 255; pal[255][1] = 255; pal[255][2] = 255;

    std::fprintf(stderr, "\nStep 2: Rendering frames...\n");
    int rowSize = (TARGET_W * 3 + 3) & ~3;

    for (int frame = 0; frame < 255; ++frame) {
        vector<uint8_t> frameData(static_cast<size_t>(rowSize) * TARGET_H, 0);
        std::atomic<int> current_frame_y{0};
        std::vector<std::thread> frame_workers;
        frame_workers.reserve(numThreads);

        for (unsigned int t = 0; t < numThreads; ++t) {
            frame_workers.emplace_back([&]() {
                while (true) {
                    int y = current_frame_y++;
                    if (y >= TARGET_H) break;

                    for (int x = 0; x < TARGET_W; ++x) {
                        uint32_t rSum = 0, gSum = 0, bSum = 0;
                        for (int j = 0; j < SCALE; ++j) {
                            size_t mapRowIdx = (size_t)(y * SCALE + j) * RAW_W;
                            for (int i = 0; i < SCALE; ++i) {
                                uint8_t t_val = iterMap[mapRowIdx + (x * SCALE + i)];
                                int colorIdx = (t_val == 255) ? 255 : (t_val - frame + 255) % 255;
                                bSum += pal[colorIdx][0];
                                gSum += pal[colorIdx][1];
                                rSum += pal[colorIdx][2];
                            }
                        }
                        int outIdx = y * rowSize + x * 3;
                        frameData[outIdx + 0] = (uint8_t)(bSum / (SCALE * SCALE));
                        frameData[outIdx + 1] = (uint8_t)(gSum / (SCALE * SCALE));
                        frameData[outIdx + 2] = (uint8_t)(rSum / (SCALE * SCALE));
                    }
                }
            });
        }
        for (auto &w : frame_workers) {
            if (w.joinable()) w.join();
        }

        char filename[64];
        std::snprintf(filename, sizeof(filename), "Mandelbrot%03d.bmp", frame);
        save_bmp(filename, frameData, TARGET_W, TARGET_H);
        std::fprintf(stderr, "Frame %d/254 saved.   \r", frame);
    }

    auto endTimePoint = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = endTimePoint - startTimePoint;
    std::fprintf(stderr, "\nAll Done! Render completed in %.1f seconds.\n", elapsed.count());
    
    return 0;
}

