package org.marine.companion;
/** She's Apples II, AUS 4527. ORC VPP via Offwind:
 * https://offwind.org/orc/5b0f27c6-bc7b-44e9-8f39-e1517d953b99
 * Knots/degrees. Predicted STW, not SOG; no current or routing model. */
public final class ApplesPolar {
 private ApplesPolar(){}
 private static final double[][] ROWS={{6,42.7,4.939349,52,5.52,60,5.83,75,6.09,90,6.02,110,5.9,120,5.75,135,5.18,140.7,4.897652,150,4.38},
{8,41.2,5.781385,52,6.53,60,6.85,75,7.07,90,7.04,110,7.12,120,6.97,135,6.38,149.2,5.518302,150,5.47},
{10,41.2,6.565526,52,7.22,60,7.42,75,7.56,90,7.6,110,7.73,120,7.64,135,7.32,148.2,6.6126,150,6.5},
{12,39.7,6.888489,52,7.54,60,7.7,75,7.84,90,7.89,110,8.1,120,8.04,135,7.81,150,7.33,155.2,7.061202},
{14,38.4,6.99253,52,7.68,60,7.86,75,8.06,90,8.12,110,8.44,120,8.43,135,8.18,150,7.78,169.2,7.136405},
{16,38,7.068431,52,7.75,60,7.95,75,8.24,90,8.36,110,8.72,120,8.83,135,8.58,150,8.12,180,7.56},
{20,38,7.131882,52,7.82,60,8.03,75,8.43,90,8.8,110,9.07,120,9.47,135,9.45,150,8.89,180,8.26}};
 private static final double[] RUN={140.7,149.2,148.2,155.2,169.2,180,180};
 static double lerp(double a,double b,double f){return a+(b-a)*f;}
 public static double signed(double a){return Math.IEEEremainder(a,360);}
 public static boolean estimated(double w){return Double.isFinite(w)&&w>0&&(w<6||w>20);}
 static int bracket(double w){if(!Double.isFinite(w)||w<=0)return -1;for(int i=0;i<6;i++)if(w<=ROWS[i+1][0])return i;return 5;}
 static double fraction(int i,double w){return (Math.max(6,Math.min(20,w))-ROWS[i][0])/(ROWS[i+1][0]-ROWS[i][0]);}
 static double edge(int i,double f,int j){return lerp(ROWS[i][j],ROWS[i+1][j],f);}
 static double row(int i,double a){double[] r=ROWS[i];if(a<=r[1])return r[2];for(int j=3;j<r.length;j+=2)if(a<=r[j])return lerp(r[j-1],r[j+1],(a-r[j-2])/(r[j]-r[j-2]));return r[r.length-1];}
 public static double speed(double w,double a){int i=bracket(w);if(i<0||!Double.isFinite(a))return Double.NaN;a=Math.abs(signed(a));double f=fraction(i,w);double lo=edge(i,f,1),hi=edge(i,f,19);if(a<lo-1e-7||a>hi+1e-7)return Double.NaN;
 // Map only the varying beat and run end sectors to each row; fixed angles interpolate directly.
 double a0=a,a1=a;
 if(a<52){double t=(a-lo)/(52-lo);a0=lerp(ROWS[i][1],52,t);a1=lerp(ROWS[i+1][1],52,t);}
 else if(a>135){double t=(a-135)/(hi-135);a0=lerp(135,ROWS[i][19],t);a1=lerp(135,ROWS[i+1][19],t);}
 return lerp(row(i,a0),row(i+1,a1),f)*Math.min(1,w/6);}
 /** Actual speed divided by predicted speed at the same wind angle and speed.
  * Above 100% is valid; missing or unsupported data must not produce a percentage. */
 public static double percent(double w,double a,double actual){
  double target=speed(w,a);
  if(!Double.isFinite(actual)||actual<0||!Double.isFinite(target)||target<=0)return Double.NaN;
  double result=100*actual/target;
  return Double.isFinite(result)?result:Double.NaN;
 }
 public static double beat(double w){int i=bracket(w);return i<0?Double.NaN:edge(i,fraction(i,w),1);}
 /** Apparent angle at the published optimum beat, using predicted boat speed through water. */
 public static double apparentBeat(double w){
  double a=beat(w),v=speed(w,a);
  if(!Double.isFinite(a)||!Double.isFinite(v))return Double.NaN;
  double r=Math.toRadians(a);
  return Math.toDegrees(Math.atan2(w*Math.sin(r),w*Math.cos(r)+v));
 }
 public static double run(double w){int i=bracket(w);return i<0?Double.NaN:lerp(RUN[i],RUN[i+1],fraction(i,w));}
 public static double target(double w,double twa,double wp){int i=bracket(w);if(i<0||!Double.isFinite(twa))return Double.NaN;
 double wind=signed(twa),side=wind<0?-1:1;
 if(!Double.isFinite(wp))return signed(wind-side*(Math.abs(wind)<=90?beat(w):run(w)));
 double lo=beat(w),hi=edge(i,fraction(i,w),19),best=0,angle=Double.NaN;
 for(int tack=0;tack<2;tack++){double sign=tack==0?side:-side;int n=(int)Math.ceil(hi-lo);
 for(int k=0;k<=n;k++){double a=Math.min(hi,lo+k),course=signed(wind-sign*a),v=speed(w,a)*Math.cos(Math.toRadians(signed(course-wp)));if(v>best+1e-7){best=v;angle=course;}}}
 return angle;}
}
