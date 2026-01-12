"""Template Attack: generative."""

import numpy as np
import scipy as sp
import collections


def template_build(traces_dict, poi):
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
    return (f, poi)


def template_attack(template, traces_test, label_test):
    """
    Perform template attack using multivariate Gaussian classifiers.

    Parameters
    ----------
    template : tuple
        A tuple of (f, poi), where:
        - f : dict[int: sp.stats.multivariate_normal]
            Maps label (int) → f(x|theta), where theta = (mean, cov)
        - poi : list[int]
            The POI indices.
    traces_test : np.ndarray
        Shape (#label x #trace, #sample), the traces to attack
    label_test : np.ndarray
        Shape (#label x #trace,), the label of the attacked traces

    Returns
    -------
    guess : np.ndarray
        Shape (#label x #trace,), the guess label
    """
    label = sorted(set(label_test))
    N_label = len(label)
    f, poi = template
    total = len(label_test)  # #label x #trace
    epsilon = 1e-300

    guess = []
    for i in range(total):
        # Compute log-likelihood for each class
        log_likelihoods = []
        for j in range(N_label):
            c = label[j]
            x = traces_test[i, poi]
            prob = f[c].pdf(x)  # f(x|theta)
            log_likelihoods.append(np.log(prob + epsilon))
        guess.append(label[np.argmax(log_likelihoods)])
    return np.array(guess)


def template_attack_report(guess, label_test):
    """
    Check the success rate and error guess of the template attack.

    Parameters
    ----------
    guess : np.ndarray
        Shape (#label x #trace,), the guess label
    label_test : np.ndarray
        Shape (#label x #trace,), the label of the attacked traces

    Returns
    -------
    None
    """
    total = len(label_test)  # #label x #trace
    success = 0
    error_guess = []

    for i in range(total):
        if guess[i] == label_test[i]:
            success += 1
        else:
            error_guess.append(int(label_test[i]))

    print(f"#Success: {success}")
    print(f"%Success: {success / total:.2%}")
    print(f"Error guess: {error_guess}")
    print(f"Counter: {collections.Counter(error_guess)}")
