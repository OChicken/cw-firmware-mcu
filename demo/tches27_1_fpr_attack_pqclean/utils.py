"""Trace pre-processing."""

import numpy as np
import scipy as sp
import pickle
import collections


###############################################################################
#                 class-coeffs map and their checker functions                #
###############################################################################

class_coeffs_map_scaled = {
    0:  [0],
    1:  [1],
    2:  [-1],
    3:  [2, 3],
    4:  [-3, -2],
    5:  [4, 5, 6, 7],
    6:  [-7, -6, -5, -4],
    7:  list(range(8, 16)),     # [8, ..., 15]
    8:  list(range(-15, -7)),   # [-15, ..., -8]
    9:  list(range(16, 23)),    # [16, ..., 22]
    10: list(range(-22, -15)),  # [-22, ..., -16]
}


class_coeffs_map_shift55 = {
    0: [2, 4, 5, 8, 9, 10, 11, 16, 17, 18, 19, 20, 21, 22],  # make zu<2^55
    1: [3, 6, 7, 12, 13, 14, 15],  # make zu>=2^55
    # 1: [3, 6, 7, 12, 13, 14, 15, 23, 24, 25, 26, 27, 28, 29, 30, 31]
}


class_coeffs_map_mul_4_5 = {
    0: [4],
    1: [5],
}
class_coeffs_map_mul_6_7 = {
    0: [6],
    1: [7],
}
class_coeffs_map_mul_8_11 = {
    0: [8],
    1: [9],
    2: [10],
    3: [11],
}
class_coeffs_map_mul_12_15 = {
    0: [12],
    1: [13],
    2: [14],
    3: [15],
}
class_coeffs_map_mul_16_22 = {
    0: [16],
    1: [17],
    2: [18],
    3: [19],
    4: [20],
    5: [21],
    6: [22],
}
class_coeffs_map_mul_2_3 = {
    0: [2],
    1: [3],
}
class_coeffs_map_mul_4_7 = {
    0: [4],
    1: [5],
    2: [6],
    3: [7]
}




def trace_categorize(traces, cls):
    """
    Categorize traces into groups based on their corresponding class.

    Parameters
    ----------
    traces : np.ndarray
        Shape (#trace/class x #class, #sample).
    cls : np.ndarray
        Shape (#trace/class x #class,).

    Returns
    -------
    traces_dict : dict[int: np.ndarray]
        Maps label (int) → traces (#trace, #sample):
        {
            cls_1: np.ndarray,  # shape (#trace/cls_1, #sample)
            cls_2: np.ndarray,  # shape (#trace/cls_2, #sample)
            ...,
            cls_n: np.ndarray   # shape (#trace/cls_n, #sample)
        }
    """
    traces_dict = collections.defaultdict(list)
    for trace, c in zip(traces, cls):
        traces_dict[c].append(trace)
    traces_dict = {k: np.stack(v) for k, v in traces_dict.items()}
    return traces_dict


###############################################################################
#                                   Filters                                   #
###############################################################################


def trace_butter_lpf(trace, sample_freq, cutoff_freq, order=4):
    """
    Apply low passed filter to trace to rm high freq noise.

    Parameters
    ----------
    trace : np.ndarray
        Shape (#label x #trace, #sample), signal to be filtered.
    sample_freq : float
        The sampling rate of the input signal in Hz, E.g. 30MHz.
    cutoff_freq : float
        The cutoff frequency for the low pass filter in Hz.
    order : int, optional
        The order of the Butterworth filter (default is 4).

    Returns
    -------
    trace_lpf : np.ndarray
        Shape (#label x #trace, #sample), filtered signal.
    """
    nyquist = 0.5 * sample_freq
    normal_cutoff = cutoff_freq / nyquist
    b, a = sp.signal.butter(order, normal_cutoff, btype='low', analog=False)
    # apply to every trace along the sample axis
    trace_lpf = sp.signal.filtfilt(b, a, trace, axis=1)
    return trace_lpf


###############################################################################
#                                    ANOVA                                    #
###############################################################################


def ftest(trace_dict):
    """
    One-way ANOVA F-statistic and its N-free effect size, per sample.

    Si Gao & Elisabeth Oswald EUROCRYPT2022.pdf:
      ESS: explained sum of squares = SS_between (B, signal)
      RSS: residual sum of squares  = SS_within  (W, noise)
      TSS: total sum of squares
      R2 = ESS/TSS = 1 - RSS/TSS = NICV

    SNR = ESS/RSS = R2 / (1-R2)
    R2  = SNR / (1+SNR)
    dfb = G-1  (dof of "between"/"signal")
    dfw = N-G  (dof of "within"/"noise")

    F  = MS_between / MS_within             (MS: mean square)
       = [SS_between/(G-1)]/[SS_within/(N-G)]
       = [SS_between/dfb]/[SS_within/dfw]
       = (ESS/dfb) / (RSS/dfw)
       = ESS/RSS x dfw/dfb
       =   SNR   x dfw/dfb
    R2 = (F*dfb) / (F*dfb + dfw)

    F grows with N (detectability, like max|t| / SOST); R2 does not
    (exploitability, like Cohen's d / SNR).
    """
    groups = [trace_dict[k] for k in sorted(trace_dict)]
    zf = len(groups)
    zr = 1
    q  = sum(g.shape[0] for g in groups)
    dfb, dfw = zf - zr, q - zf               # between-group, within-group
    F, _ = sp.stats.f_oneway(*groups)        # per-sample F, shape (#sample,)
    dof = (dfb, dfw)
    return F, dof


def calc_Fcrit(F, dof, alpha=1e-3):
    # Bonferroni correction, α = 1e-3
    dfb, dfw = dof
    n_cycle = len(F)
    F_crit = sp.stats.f.ppf(1 - alpha / n_cycle, dfb, dfw)
    print(f"F crit = {F_crit:.6f} (Bonferroni correction: alpha={alpha}/{n_cycle})")
    return F_crit


def calc_R2(F, dof):
    """
    Per-sample R² (= η² = NICV), the N-free effect size, from the F-statistic.

        R² = ESS/TSS = SS_between/SS_total
           = (F·dfb) / (F·dfb + dfw)
           = SNR / (1 + SNR)

    R² ∈ [0, 1] and, unlike F itself, does not grow with N -- it measures
    exploitability (how much of the variance is class-dependent signal), not
    detectability.

    Parameters
    ----------
    F : np.ndarray
        Shape (#sample,), per-sample F-statistic from ftest().
    dof : tuple[int, int]
        (dfb, dfw) = (G-1, N-G), the between-/within-group degrees of freedom.

    Returns
    -------
    R2 : np.ndarray
        Shape (#sample,), per-sample R² in [0, 1].
    """
    dfb, dfw = dof
    R2 = (F * dfb) / (F * dfb + dfw)
    print(f"Max R2: {np.max(R2):.4f}")
    return R2


def calc_snr(F, dof):
    """
    Per-sample SNR (size-weighted, Mangard) from the F-statistic.

        SNR = ESS/RSS = SS_between/SS_within
            = F·dfb/dfw
            = R² / (1 - R²)

    Equivalently F = SNR · dfw/dfb.  This matches the size-weighted SNR computed
    directly from the grouped traces, and like R² it is N-free (exploitability).

    Parameters
    ----------
    F : np.ndarray
        Shape (#sample,), per-sample F-statistic from ftest().
    dof : tuple[int, int]
        (dfb, dfw) = (G-1, N-G), the between-/within-group degrees of freedom.

    Returns
    -------
    snr : np.ndarray
        Shape (#sample,), per-sample signal-to-noise ratio.
    """
    dfb, dfw = dof
    snr = F * dfb / dfw
    print(f"Max SNR: {np.max(snr):.4f}")
    return snr


###############################################################################
#                                 select POIs                                 #
###############################################################################

def select_poi_max_rank(array, N_poi, poi_space):
    """
    Select POI from the array acc.to. max rank.

    Parameters
    ----------
    array : ndarray
        Shape (#sample,), the t-score or SNR or SOD.
    N_poi : int
        The maximum number of POIs to select from the array.
    poi_space : int
        The number of adjacent indices (before and after) that should not be
        selected once a POI has been specified.
        This parameter addresses the tendency for maximum values in the array
        to cluster together.
        By setting 'poi_space' to a positive integer (e.g., 3), one can
        mitigate the over-concentration of selected points and ensure diversity
        in the selection. The following illustration depicts this concept:

               |
              ||
              |||
              ||||      |
              ||||      ||
        |     ||||     |||
        ||    ||||     ||||

        It's recommended to adjust 'poi_space' based on empirical observations.

    Returns
    -------
    poi : list[int]
        A list of indices representing the selected POIs. All entries are
        integers within the range of #sample.
    """
    array_tmp = array.copy()

    poi = []

    for i in range(N_poi):
        nextPOI = np.argmax(array_tmp)
        poi.append(int(nextPOI))
        poiMin = max(0, nextPOI - poi_space)
        poiMax = min(nextPOI + poi_space, len(array_tmp) - 1)
        for j in range(poiMin, poiMax+1):
            array_tmp[j] = 0
    return poi


###############################################################################
#                               Template Attack                               #
###############################################################################


def gaussian_profile(traces_dict, poi, template_name):
    """
    Build mean and covariance templates per class at selected POIs.

    Parameters
    ----------
    traces_dict : dict[int: np.ndarray]
        Maps label (int) → traces (#trace, #sample):
        {
            label_1: np.ndarray,  # shape (#trace/label_1, #sample)
            label_2: np.ndarray,  # shape (#trace/label_2, #sample)
            ...,
            label_n: np.ndarray   # shape (#trace/label_n, #sample)
        }
    poi : list[int]
        List of sample indices to extract as POIs

    Returns
    -------
    template : tuple
        A tuple of (f, poi), where:
        - f : dict[int: sp.stats.multivariate_normal]
            Maps label (int) → f(x|theta), where theta = (mean, cov)
        - poi : list[int]
            The POI indices.
    Notes
    -----
    'f' is mathematically f(x|theta), where theta = (mean, cov), constructed by
        f[c] = sp.stats.multivariate_normal(mean[c], cov[c])
    where
    mean : dict[int: np.ndarray]
        Maps label (int) → poi mean (#poi,)
        {
            label_1: np.ndarray,  # shape (#poi,)
            label_2: np.ndarray,  # shape (#poi,)
            ...,
            label_n: np.ndarray,  # shape (#poi,)
        }
    cov: dict[int: np.ndarray]
        Maps label (int) → poi cov (#poi, #poi)
        {
            label_1: np.ndarray,  # shape (#poi, #poi)
            label_2: np.ndarray,  # shape (#poi, #poi)
            ...,
            label_n: np.ndarray,  # shape (#poi, #poi)
        }

    Therefore we can extract mean and cov via
    - mean = {k: v.mean for k, v in f.items()}
    - cov = {k: v.cov for k, v in f.items()}
    """
    label = sorted(traces_dict.keys())
    N_poi = len(poi)

    trace_mean = {}
    mean = {}
    cov = {}
    f = {}
    for c in label:
        trace_mean[c] = np.mean(traces_dict[c], axis=0)
        mean[c] = np.zeros((N_poi))
        cov[c] = np.zeros((N_poi, N_poi))
        for i in range(N_poi):
            mean[c][i] = trace_mean[c][poi[i]]
            for j in range(N_poi):
                xi = traces_dict[c][:, poi[i]]
                xj = traces_dict[c][:, poi[j]]
                cov[c][i, j] = np.cov(xi, xj)[0, 1]
        # f(x|theta[c]), theta[c] = (mean, cov)
        f[c] = sp.stats.multivariate_normal(mean[c], cov[c])
    template = (f, poi)
    with open(template_name, 'wb') as fp:
        pickle.dump(template, fp)
    return template


def gaussian_inference(traces_test, template_name):
    """
    Gaussian-template inference returning per-class posterior PROBABILITIES.

    This returns the full normalized probability vector per trace.  It is
    (a) faithful to the Gaussian template idea --- it uses the pdf, not a hard
        decision --- and
    (b) drop-in compatible with the MLE machinery (mle_distribution /
        mle_choose_value), exactly like a softmax classifier's output.

    Parameters
    ----------
    traces_test : np.ndarray
        Shape (#trace, #sample), the traces to classify.
    template_name : str
        Path to the pickled (f, poi) template written by gaussian_profile, where
        f is dict[class -> sp.stats.multivariate_normal] and poi is the POI list.

    Returns
    -------
    prob : np.ndarray
        Shape (#trace, #class), per-class posterior probability under a uniform
        prior (softmax over the per-class Gaussian log-likelihoods).
    """
    with open(template_name, 'rb') as fp:
        f, poi = pickle.load(fp)
    n_class = len(f)
    X = np.asarray(traces_test)[:, poi]
    logp = np.empty((X.shape[0], n_class))
    for c in range(n_class):
        logp[:, c] = f[c].logpdf(X)                 # log f(x|theta_c)
    # posterior under a uniform prior = softmax over per-class log-likelihoods
    logp -= logp.max(axis=1, keepdims=True)
    prob = np.exp(logp)
    prob /= prob.sum(axis=1, keepdims=True)
    return prob


def gaussian_guess(prob):
    """
    Hard label (argmax) from per-class posterior probabilities.

    This is the *decision* half of the Gaussian template attack; the
    *probability* half is gaussian_inference, which turns traces into the per-class
    posterior.  Splitting them this way lets the posterior feed the MLE
    machinery (mle_distribution / mle_choose_value), while gaussian_guess is just
    the final argmax over the classes.

    Parameters
    ----------
    prob : np.ndarray
        Shape (#trace, #class), per-class posterior probability, as returned by
        gaussian_inference.

    Returns
    -------
    guess : np.ndarray
        Shape (#trace,), the argmax class id per trace.
    """
    return np.argmax(prob, axis=1)


###############################################################################
#                        Stage Stats Correctness Report                       #
###############################################################################


def stats_init():
    return collections.defaultdict(lambda:
                                   {"ok": 0,
                                    "total": 0,
                                    "misroute": 0,
                                    "counter": {},
                                    "error_guess": []})


def report_sr(key_type, leakage, key, stage_stats, item_dict, truth_fn):
    """
    Report success rate of key guess.

    key_type: "profile" or "f" or "g"
    leakage: "scaled", "shift55", "mul45", "mul67"  (or "mul23", "mul47" when SKIP_SHIFT55)

    "ok" a.k.a. "correct"
    "misroute" a.k.a. "skipped"

    Print, and store (by overwrite) into stage_stats[leakage], the per-stage correctness
    of one attacked key row against its ground-truth coefficients.
      scaled : all 512 coeffs, no routing dependency → the clean O3-vs-Os number.
      shift55/mul : conditioned on upstream routing; "mis-routed here" counts the
                    coeffs that landed in the stage due to an upstream (scaled) error
                    (their true value does not even belong to the stage's domain).

    Parameters
    ----------
    key_type : str
        "profile", "f", or "g" --- which key is being reported (the profiling key,
        or the f / g half of an attacked key). Identifies the key in the printed line.
    leakage : str
        Stage name, and the key into stage_stats: "scaled", "shift55", "mul45",
        "mul67", or the skip-shift55 stages "mul23", "mul47".
    key : array-like of int
        Ground-truth coefficient row (length FALCON_N) of the attacked key half,
        e.g. Falcon512_f_1000[key_id]. Indexed by the coefficient indices of item_dict.
    stage_stats : dict
        Per-stage accumulator; stage_stats[leakage] → {"ok", "total", "misroute",
        "error_guess"}. One is kept per key_type --- stage_stats_f, stage_stats_g,
        stage_stats_profile. Written by OVERWRITE (not +=) with this key's snapshot,
        so it holds only the most recent key and error_guess stays scoped to that key
        for debugging; cross-key totals are folded elsewhere (the Main loop).
    item_dict : dict
        {coeff_index: predicted_label} from this stage's classifier (argmax / MLE).
    truth_fn : callable
        int(coeff value) → expected label, or None when the value is outside this
        stage's domain. A None marks the coefficient as mis-routed by an upstream
        stage: it is excluded from ok/total and counted under "misroute".

    Returns
    -------
    None
        Side effects only: prints one "[key_type] [leakage] ok/total = acc" line and
        stores the snapshot in stage_stats[leakage]; each error_guess entry is the
        tuple (idx, true_value, pred, true_label).
    """
    ok = total = misroute = 0
    error_guess = []
    for idx, pred in item_dict.items():
        true = truth_fn(int(key[idx]))
        if true is None:                          # true value not in this stage's domain
            misroute += 1
            continue
        total += 1
        pred = int(pred)
        if pred == true:
            ok += 1
        else:
            error_guess.append((idx, int(key[idx]), pred, true))
    counter = collections.Counter(true for *_, true in error_guess)
    if total:
        line = f"[{key_type}] [{leakage:>10}] {ok}/{total} = {ok/total:.4f}"
    else:
        line = f"[{key_type}] [{leakage:>10}] n/a"
    if misroute:
        line += f"   (mis-routed here: {misroute})"
    print(line)
    s = stage_stats[leakage]
    s["ok"] = ok
    s["total"]  = total
    s["misroute"] = misroute
    s["counter"] = counter
    s["error_guess"] = error_guess


def report_error(leakage, stage_stats, class_coeffs_map):
    s = stage_stats[leakage]
    print("error count per class  (class = labels: count):")
    for c, cnt in dict(s["counter"]).items():
        print(f"  class {c} = {class_coeffs_map[c]}: {cnt}")
    print("error guesses  (coeff idx: true → pred):")
    for idx, _, pred, true in s["error_guess"]:
        print(f"  key[{idx:4d}]: class {true} {class_coeffs_map[true]} → class {pred} {class_coeffs_map[pred]}")
