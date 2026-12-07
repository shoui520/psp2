/* the mixed radix complex FFT of R. C. Singleton as carried by the 3GPP enhanced aacPlus float reference (cfftn.c),
 * without its operation counters */
#include "naac_front.h"

#define MAX_FACTORS 23
#define MAX_PERM 209
#define NFACTOR 11
#define SIN60 0.86602540378443865
#define COS72 0.30901699437494742
#define SIN72 0.95105651629515357

SceInt32 __f98ComplexFftCore(float *Re, float *Im, SceInt32 nTotal, SceInt32 nPass, SceInt32 nSpan, SceInt32 iSign)
{
	int done, again;
	int ii, mfactor, kspan, ispan, inc;
	int j, jc, jf, jj, k, pos1, pos2, pos3 = 0, pos4, kk, kt, nn, ns, nt;

	double radf;
	double cos1, cos2 = 0.0, cos3 = 0.0, cd;
	double sin1, sin2 = 0.0, sin3 = 0.0, sd;
	float ak, bk, akp, bkp, ajp, bjp, ajm, bjm, akm, bkm, aj, bj, aa, bb;

	float Rtmp[MAX_FACTORS];
	float Itmp[MAX_FACTORS];
	double Cos[MAX_FACTORS];
	double Sin[MAX_FACTORS];

	int Perm[MAX_PERM];
	int factor[NFACTOR];

	double sin60 = SIN60;
	double cos72 = COS72;
	double sin72 = SIN72;
	double pi2 = NAAC_PI;

	Re--;
	Im--;

	if (nPass < 2) {
		return 0;
	}

	inc = iSign;
	if (iSign < 0) {
		sin72 = -sin72;
		sin60 = -sin60;
		pi2 = -pi2;
		inc = -inc;
	}

	nt = inc * nTotal;
	ns = inc * nSpan;
	kspan = ns;

	nn = nt - inc;

	jc = ns / nPass;

	radf = pi2 * (double)jc;
	pi2 *= 2.0;

	ii = 0;
	jf = 0;

	mfactor = 0;
	k = nPass;

	while (k % 16 == 0) {
		mfactor++;

		factor[mfactor - 1] = 4;

		k /= 16;
	}

	j = 3;
	jj = 9;

	do {
		while (k % jj == 0) {
			mfactor++;

			factor[mfactor - 1] = j;

			k /= jj;
		}

		j += 2;

		jj = j * j;
	} while (jj <= k);

	if (k <= 4) {
		kt = mfactor;
		factor[mfactor] = k;

		if (k != 1) {
			mfactor++;
		}
	} else {
		if (k - (k / 4 << 2) == 0) {
			mfactor++;
			factor[mfactor - 1] = 2;
			k /= 4;
		}

		kt = mfactor;
		j = 2;

		do {
			if (k % j == 0) {
				mfactor++;

				factor[mfactor - 1] = j;

				k /= j;
			}
			j = ((j + 1) / 2 << 1) + 1;
		} while (j <= k);
	}

	if (kt) {
		j = kt;

		do {
			mfactor++;

			factor[mfactor - 1] = factor[j - 1];

			j--;
		} while (j);
	}

	if (mfactor > NFACTOR) {
		return 0;
	}

	done = 0;
	while (!done) {
		sd = radf / (double)kspan;

		cd = naacTrigf(NAAC_TRIG_SIN, sd);

		cd = 2.0 * cd * cd;

		sd = naacTrigf(NAAC_TRIG_SIN, sd + sd);

		kk = 1;

		ii++;

		switch (factor[ii - 1]) {
		case 2:
			kspan /= 2;

			pos1 = kspan + 2;

			do {
				do {
					pos2 = kk + kspan;

					ak = Re[pos2];
					bk = Im[pos2];

					Re[pos2] = Re[kk] - ak;
					Im[pos2] = Im[kk] - bk;
					Re[kk] += ak;
					Im[kk] += bk;

					kk = pos2 + kspan;
				} while (kk <= nn);

				kk -= nn;
			} while (kk <= jc);

			if (kk > kspan) {
				done = 1;
				break;
			}

			do {
				cos1 = 1.0 - cd;

				sin1 = sd;

				do {
					do {
						do {
							pos2 = kk + kspan;
							ak = Re[kk] - Re[pos2];
							bk = Im[kk] - Im[pos2];

							Re[kk] += Re[pos2];
							Im[kk] += Im[pos2];

							Re[pos2] = (float)(cos1 * ak - sin1 * bk);

							Im[pos2] = (float)(sin1 * ak + cos1 * bk);

							kk = pos2 + kspan;
						} while (kk < nt);

						pos2 = kk - nt;

						cos1 = -cos1;

						kk = pos1 - pos2;
					} while (kk > pos2);

					ak = (float)(cos1 - (cd * cos1 + sd * sin1));

					sin1 = sd * cos1 - cd * sin1 + sin1;

					cos1 = 2.0 - (ak * ak + sin1 * sin1);

					sin1 *= cos1;
					cos1 *= ak;

					kk += jc;
				} while (kk < pos2);

				pos1 += inc + inc;

				kk = (pos1 - kspan) / 2 + jc;
			} while (kk <= jc + jc);
			break;

		case 4:
			ispan = kspan;

			kspan /= 4;

			do {
				cos1 = 1.0;
				sin1 = 0.0;

				do {
					do {
						pos1 = kk + kspan;
						pos2 = pos1 + kspan;
						pos3 = pos2 + kspan;

						akp = Re[kk] + Re[pos2];
						akm = Re[kk] - Re[pos2];
						ajp = Re[pos1] + Re[pos3];
						ajm = Re[pos1] - Re[pos3];
						bkp = Im[kk] + Im[pos2];
						bkm = Im[kk] - Im[pos2];
						bjp = Im[pos1] + Im[pos3];
						bjm = Im[pos1] - Im[pos3];

						Re[kk] = akp + ajp;
						Im[kk] = bkp + bjp;

						ajp = akp - ajp;
						bjp = bkp - bjp;

						if (iSign < 0) {
							akp = akm + bjm;
							bkp = bkm - ajm;
							akm -= bjm;
							bkm += ajm;
						} else {
							akp = akm - bjm;
							bkp = bkm + ajm;
							akm += bjm;
							bkm -= ajm;
						}

						if (sin1 != 0.0) {
							Re[pos1] = (float)(akp * cos1 - bkp * sin1);
							Re[pos2] = (float)(ajp * cos2 - bjp * sin2);
							Re[pos3] = (float)(akm * cos3 - bkm * sin3);

							Im[pos1] = (float)(akp * sin1 + bkp * cos1);
							Im[pos2] = (float)(ajp * sin2 + bjp * cos2);
							Im[pos3] = (float)(akm * sin3 + bkm * cos3);
						} else {
							Re[pos1] = akp;
							Re[pos2] = ajp;
							Re[pos3] = akm;
							Im[pos1] = bkp;
							Im[pos2] = bjp;
							Im[pos3] = bkm;
						}
						kk = pos3 + kspan;
					} while (kk <= nt);

					cos2 = cos1 - (cd * cos1 + sd * sin1);

					sin1 = sd * cos1 - cd * sin1 + sin1;

					cos1 = 2.0 - (cos2 * cos2 + sin1 * sin1);

					sin1 *= cos1;
					cos1 *= cos2;

					cos2 = cos1 * cos1 - sin1 * sin1;

					sin2 = 2.0 * cos1 * sin1;

					cos3 = cos2 * cos1 - sin2 * sin1;

					sin3 = cos2 * sin1 + sin2 * cos1;

					kk = kk - nt + jc;
				} while (kk <= kspan);

				kk = kk - kspan + inc;
			} while (kk <= jc);

			if (kspan == jc)
				done = 1;
			break;

		default:
			k = factor[ii - 1];
			ispan = kspan;
			kspan /= k;

			switch (k) {
			case 3:

				do {
					do {
						pos1 = kk + kspan;
						pos2 = pos1 + kspan;

						ak = Re[kk];
						bk = Im[kk];

						aj = Re[pos1] + Re[pos2];
						bj = Im[pos1] + Im[pos2];

						Re[kk] = ak + aj;
						Im[kk] = bk + bj;

						ak -= 0.5f * aj;
						bk -= 0.5f * bj;

						aj = (float)((Re[pos1] - Re[pos2]) * sin60);
						bj = (float)((Im[pos1] - Im[pos2]) * sin60);

						Re[pos1] = ak - bj;
						Re[pos2] = ak + bj;
						Im[pos1] = bk + aj;
						Im[pos2] = bk - aj;

						kk = pos2 + kspan;
					} while (kk < nn);

					kk -= nn;
				} while (kk <= kspan);
				break;

			case 5:

				cos2 = cos72 * cos72 - sin72 * sin72;

				sin2 = 2.0 * cos72 * sin72;

				do {
					do {
						pos1 = kk + kspan;
						pos2 = pos1 + kspan;
						pos3 = pos2 + kspan;
						pos4 = pos3 + kspan;

						akp = Re[pos1] + Re[pos4];
						akm = Re[pos1] - Re[pos4];
						bkp = Im[pos1] + Im[pos4];
						bkm = Im[pos1] - Im[pos4];
						ajp = Re[pos2] + Re[pos3];
						ajm = Re[pos2] - Re[pos3];
						bjp = Im[pos2] + Im[pos3];
						bjm = Im[pos2] - Im[pos3];

						aa = Re[kk];
						bb = Im[kk];

						Re[kk] = aa + akp + ajp;
						Im[kk] = bb + bkp + bjp;

						ak = (float)(akp * cos72 + ajp * cos2 + aa);
						bk = (float)(bkp * cos72 + bjp * cos2 + bb);

						aj = (float)(akm * sin72 + ajm * sin2);
						bj = (float)(bkm * sin72 + bjm * sin2);

						Re[pos1] = ak - bj;
						Re[pos4] = ak + bj;
						Im[pos1] = bk + aj;
						Im[pos4] = bk - aj;

						ak = (float)(akp * cos2 + ajp * cos72 + aa);
						bk = (float)(bkp * cos2 + bjp * cos72 + bb);

						aj = (float)(akm * sin2 - ajm * sin72);
						bj = (float)(bkm * sin2 - bjm * sin72);

						Re[pos2] = ak - bj;
						Re[pos3] = ak + bj;
						Im[pos2] = bk + aj;
						Im[pos3] = bk - aj;

						kk = pos4 + kspan;
					} while (kk < nn);

					kk -= nn;
				} while (kk <= kspan);
				break;

			default:

				if (k != jf) {
					jf = k;

					sin1 = pi2 / (double)k;

					cos1 = naacTrigf(NAAC_TRIG_COS, sin1);
					sin1 = naacTrigf(NAAC_TRIG_SIN, sin1);

					if (jf > MAX_FACTORS) {
						return 0;
					}

					Cos[jf - 1] = 1.0;
					Sin[jf - 1] = 0.0;

					j = 1;

					do {
						Cos[j - 1] = Cos[k - 1] * cos1 + Sin[k - 1] * sin1;

						Sin[j - 1] = Cos[k - 1] * sin1 - Sin[k - 1] * cos1;

						k--;

						Cos[k - 1] = Cos[j - 1];

						Sin[k - 1] = -Sin[j - 1];

						j++;
					} while (j < k);
				}

				do {
					do {
						pos1 = kk;

						pos2 = kk + ispan;

						ak = aa = Re[kk];
						bk = bb = Im[kk];

						j = 1;

						pos1 += kspan;

						do {
							pos2 -= kspan;

							j++;

							Rtmp[j - 1] = Re[pos1] + Re[pos2];

							ak += Rtmp[j - 1];

							Itmp[j - 1] = Im[pos1] + Im[pos2];

							bk += Itmp[j - 1];

							j++;

							Rtmp[j - 1] = Re[pos1] - Re[pos2];
							Itmp[j - 1] = Im[pos1] - Im[pos2];

							pos1 += kspan;
						} while (pos1 < pos2);

						Re[kk] = ak;
						Im[kk] = bk;

						pos1 = kk;

						pos2 = kk + ispan;

						j = 1;

						do {
							pos1 += kspan;
							pos2 -= kspan;

							jj = j;
							ak = aa;
							bk = bb;
							aj = 0.0;
							bj = 0.0;
							k = 1;

							do {
								k++;

								ak += (float)(Rtmp[k - 1] * Cos[jj - 1]);
								bk += (float)(Itmp[k - 1] * Cos[jj - 1]);

								k++;

								aj += (float)(Rtmp[k - 1] * Sin[jj - 1]);
								bj += (float)(Itmp[k - 1] * Sin[jj - 1]);

								jj += j;

								if (jj > jf) {
									jj -= jf;
								}
							} while (k < jf);

							k = jf - j;

							Re[pos1] = ak - bj;
							Im[pos1] = bk + aj;
							Re[pos2] = ak + bj;
							Im[pos2] = bk - aj;

							j++;
						} while (j < k);

						kk += ispan;
					} while (kk <= nn);

					kk -= nn;
				} while (kk <= kspan);
				break;
			}

			if (ii == mfactor) {
				done = 1;
				break;
			}

			kk = jc + 1;

			do {
				cos2 = 1.0 - cd;

				sin1 = sd;

				do {
					cos1 = cos2;
					sin2 = sin1;

					kk += kspan;

					do {
						do {
							ak = Re[kk];

							Re[kk] = (float)(cos2 * ak - sin2 * Im[kk]);

							Im[kk] = (float)(sin2 * ak + cos2 * Im[kk]);

							kk += ispan;
						} while (kk <= nt);

						ak = (float)(sin1 * sin2);

						sin2 = sin1 * cos2 + cos1 * sin2;

						cos2 = cos1 * cos2 - ak;

						kk = kk - nt + kspan;
					} while (kk <= ispan);

					cos2 = cos1 - (cd * cos1 + sd * sin1);

					sin1 += sd * cos1 - cd * sin1;

					cos1 = 2.0 - (cos2 * cos2 + sin1 * sin1);

					sin1 *= cos1;
					cos2 *= cos1;

					kk = kk - ispan + jc;
				} while (kk <= kspan);

				kk = kk - kspan + jc + inc;
			} while (kk <= jc + jc);
			break;
		}
	}

	Perm[0] = ns;

	if (kt) {
		k = kt + kt + 1;

		if (mfactor < k) {
			k--;
		}

		j = 1;

		Perm[k] = jc;

		do {
			Perm[j] = Perm[j - 1] / factor[j - 1];

			Perm[k - 1] = Perm[k] * factor[j - 1];

			j++;
			k--;
		} while (j < k);

		pos3 = Perm[k];
		kspan = Perm[1];

		kk = jc + 1;
		pos2 = kspan + 1;

		j = 1;

		if (nPass != nTotal) {
			do {
				do {
					do {
						k = kk + jc;

						do {
							ak = Re[kk];
							Re[kk] = Re[pos2];
							Re[pos2] = ak;
							bk = Im[kk];
							Im[kk] = Im[pos2];
							Im[pos2] = bk;

							kk += inc;
							pos2 += inc;
						} while (kk < k);

						kk += ns - jc;
						pos2 += ns - jc;
					} while (kk < nt);

					pos2 = pos2 - nt + kspan;
					kk = kk - nt + jc;
				} while (pos2 < ns);
				again = 0;
				do {
					do {
						pos2 -= Perm[j - 1];

						j++;

						pos2 = Perm[j] + pos2;
					} while (pos2 > Perm[j - 1]);

					j = 1;

					do {
						if (kk < pos2) {
							again = 1;
							break;
						}

						kk += jc;
						pos2 += kspan;
					} while (pos2 < ns);
				} while (!again && kk < ns);
			} while (again);
		} else {
			do {
				do {
					ak = Re[kk];
					Re[kk] = Re[pos2];
					Re[pos2] = ak;
					bk = Im[kk];
					Im[kk] = Im[pos2];
					Im[pos2] = bk;

					kk += inc;
					pos2 += kspan;
				} while (pos2 < ns);
				again = 0;
				do {
					do {
						pos2 -= Perm[j - 1];

						j++;

						pos2 = Perm[j] + pos2;
					} while (pos2 > Perm[j - 1]);

					j = 1;

					do {
						if (kk < pos2) {
							again = 1;
							break;
						}

						kk += inc;
						pos2 += kspan;
					} while (pos2 < ns);
				} while (!again && kk < ns);
			} while (again);
		}

		jc = pos3;
	}

	if ((kt << 1) + 1 >= mfactor) {
		return 1;
	}

	ispan = Perm[kt];

	j = mfactor - kt;

	factor[j] = 1;

	do {
		factor[j - 1] *= factor[j];

		j--;
	} while (j != kt);

	kt++;

	nn = factor[kt - 1] - 1;

	if (nn > MAX_PERM) {
		return 0;
	}

	j = jj = 0;

	for (;;) {
		k = kt + 1;

		pos2 = factor[kt - 1];
		kk = factor[k - 1];

		j++;

		if (j > nn)
			break;

		jj += kk;

		while (jj >= pos2) {
			jj -= pos2;

			pos2 = kk;

			k++;

			kk = factor[k - 1];

			jj += kk;
		}

		Perm[j - 1] = jj;
	}

	j = 0;

	for (;;) {
		do {
			j++;

			kk = Perm[j - 1];
		} while (kk < 0);

		if (kk != j) {
			do {
				k = kk;
				kk = Perm[k - 1];

				Perm[k - 1] = -kk;
			} while (kk != j);

			pos3 = kk;
		} else {
			Perm[j - 1] = -j;

			if (j == nn)
				break;
		}
	}

	for (;;) {
		j = pos3 + 1;

		nt -= ispan;

		ii = nt - inc + 1;

		if (nt < 0)
			break;

		do {
			do {
				j--;
			} while (Perm[j - 1] < 0);

			jj = jc;

			do {
				kspan = jj;

				if (jj > MAX_FACTORS * inc) {
					kspan = MAX_FACTORS * inc;
				}

				jj -= kspan;

				k = Perm[j - 1];

				kk = jc * k + ii + jj;

				pos1 = kk + kspan;

				pos2 = 0;

				do {
					pos2++;

					Rtmp[pos2 - 1] = Re[pos1];
					Itmp[pos2 - 1] = Im[pos1];

					pos1 -= inc;
				} while (pos1 != kk);

				do {
					pos1 = kk + kspan;

					pos2 = pos1 - jc * (k + Perm[k - 1]);

					k = -Perm[k - 1];

					do {
						Re[pos1] = Re[pos2];
						Im[pos1] = Im[pos2];

						pos1 -= inc;
						pos2 -= inc;
					} while (pos1 != kk);

					kk = pos2;
				} while (k != j);

				pos1 = kk + kspan;

				pos2 = 0;

				do {
					pos2++;

					Re[pos1] = Rtmp[pos2 - 1];
					Im[pos1] = Itmp[pos2 - 1];

					pos1 -= inc;
				} while (pos1 != kk);
			} while (jj);
		} while (j != 1);
	}

	return 1;
}

/* the transform of interleaved complex data, real parts at even and imaginary parts at odd indices */
SceInt32 __f98ComplexFft(float *data, SceInt32 points, SceInt32 sign)
{
	return __f98ComplexFftCore(data, data + 1, points, points, points, 2 * sign);
}
