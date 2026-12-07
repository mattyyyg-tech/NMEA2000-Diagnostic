package org.marine.companion;
import java.util.*;
/** Separate, observational heel bins. No simulated samples, no automatic control. */
final class HeelLearning {
 static final int WINDOW=20,MIN_WINDOWS=5;
 private String key; private int n; private double sum,min,max;
 private final Map<String,double[][]> bins=new HashMap<>();
 void reset(){key=null;n=0;sum=0;min=Double.POSITIVE_INFINITY;max=0;}
 static String condition(int rig,double w,double a,boolean water){
  if(!Double.isFinite(w)||!Double.isFinite(a)||w<6||w>20||Math.abs(a)<30||Math.abs(a)>180)return null;
  return rig+":"+(water?"STW":"GPS")+":"+(a<0?"P":"S")+":"+(int)Math.floor(w/2)+":"+(int)Math.floor(Math.abs(a)/10);
 }
 static int heelBin(double heel){return Double.isFinite(heel)&&Math.abs(heel)<=45?(int)Math.round(Math.abs(heel)/5):-1;}
 // Returns completed bin update; persist only complete 20-second stable windows.
 boolean sample(String condition,double heel,double speed){
  int b=heelBin(heel);
  if(condition==null||b<0||!Double.isFinite(speed)||speed<1.5||speed>18){reset();return false;}
  String k=condition+":"+b;
  if(!k.equals(key)){reset();key=k;}
  min=Math.min(min,speed);max=Math.max(max,speed);
  if(max-min>1.0){reset();return false;}
  sum+=speed;n++;
  if(n<WINDOW)return false;
  double[][] z=bins.computeIfAbsent(condition,x->new double[10][2]);
  double avg=sum/n;z[b][0]++;z[b][1]+=(avg-z[b][1])/z[b][0];
  reset();return true;
 }
 double target(String condition){
  double[][] z=bins.get(condition);if(z==null)return Double.NaN;
  int eligible=0,best=-1;double speed=-1;
  for(int i=0;i<z.length;i++)if(z[i][0]>=MIN_WINDOWS){eligible++;if(z[i][1]>speed){best=i;speed=z[i][1];}}
  return eligible>=2?best*5.0:Double.NaN;
 }
 String encode(){StringBuilder b=new StringBuilder();for(Map.Entry<String,double[][]> e:bins.entrySet())for(int i=0;i<10;i++){double[] z=e.getValue()[i];if(z[0]>0)b.append(e.getKey()).append(",").append(i).append(",").append((long)z[0]).append(",").append(z[1]).append("\n");}return b.toString();}
 void decode(String data){bins.clear();for(String line:data.split("\n")){try{String[] s=line.split(",");int i=Integer.parseInt(s[1]);double count=Double.parseDouble(s[2]),mean=Double.parseDouble(s[3]);if(i<0||i>=10||!Double.isFinite(count)||count<1||!Double.isFinite(mean)||mean<1.5||mean>18)continue;double[][] z=bins.computeIfAbsent(s[0],x->new double[10][2]);z[i][0]=count;z[i][1]=mean;}catch(Exception ignored){}}reset();}
}
