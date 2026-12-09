package org.marine.companion;
public class PerformanceTest {
 static void near(double a,double b){if(!Double.isFinite(a)||Math.abs(a-b)>1e-5)throw new AssertionError(a+" != "+b);}
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 public static void main(String[] args){
  near(ApplesPolar.percent(12,60,7.70),100);
  near(ApplesPolar.percent(12,-60,6.16),80);
  near(ApplesPolar.percent(12,60,8.47),110);
  near(ApplesPolar.percent(12,60,0),0);
  check(Double.isNaN(ApplesPolar.percent(12,60,Double.NaN)));
  check(Double.isNaN(ApplesPolar.percent(12,60,-1)));
  near(ApplesPolar.percent(22,60,8.03),100);
  check(Double.isNaN(ApplesPolar.percent(12,20,7)));
  near(ApplesPolar.speed(12,60),7.70);near(ApplesPolar.speed(12,-60),7.70);
  near(ApplesPolar.speed(11,60),7.56);near(ApplesPolar.beat(12),39.7);near(ApplesPolar.run(20),180);
  near(ApplesPolar.speed(6,140.7),4.897652);near(ApplesPolar.speed(14,150),7.78);near(ApplesPolar.speed(20,180),8.26);
  near(ApplesPolar.speed(5,60),5.83*5/6);near(ApplesPolar.speed(3,60),5.83/2);near(ApplesPolar.speed(30,60),8.03);check(Double.isNaN(ApplesPolar.speed(0,60)));check(Double.isNaN(ApplesPolar.speed(-1,60)));check(ApplesPolar.estimated(3)&&ApplesPolar.estimated(30)&&!ApplesPolar.estimated(6)&&!ApplesPolar.estimated(20));check(Double.isNaN(ApplesPolar.speed(6,170)));check(Double.isNaN(ApplesPolar.speed(12,20)));
  near(ApplesPolar.apparentBeat(12),Math.toDegrees(Math.atan2(12*Math.sin(Math.toRadians(39.7)),12*Math.cos(Math.toRadians(39.7))+6.888489)));
  check(ApplesPolar.apparentBeat(6)<ApplesPolar.beat(6));
  check(ApplesPolar.apparentBeat(20)<ApplesPolar.beat(20));
  near(ApplesPolar.apparentBeat(5),ApplesPolar.apparentBeat(6));
  check(Double.isFinite(ApplesPolar.apparentBeat(21)));
  near(ApplesPolar.beat(11),40.45);
  near(ApplesPolar.target(12,60,Double.NaN),20.3);near(ApplesPolar.target(12,-60,Double.NaN),-20.3);
  near(ApplesPolar.target(12,60,60),20.3);
  near(ApplesPolar.target(25,60,60),ApplesPolar.target(20,60,60));near(ApplesPolar.target(3,60,60),ApplesPolar.target(6,60,60));check(Double.isNaN(ApplesPolar.target(0,60,60)));
  HeelLearning h=new HeelLearning();String k=HeelLearning.condition(0,12,60,false);
  for(int i=0;i<100;i++)h.sample(k,-10,6.5);
  check(Double.isNaN(h.target(k)));
  for(int i=0;i<100;i++)h.sample(k,-15,7.0);
  near(h.target(k),15);
  check(Double.isNaN(h.target(HeelLearning.condition(1,12,60,false))));
  check(Double.isNaN(h.target(HeelLearning.condition(0,12,60,true))));
  check(Double.isNaN(h.target(HeelLearning.condition(0,12,-60,false))));
  HeelLearning restored=new HeelLearning();restored.decode(h.encode());near(restored.target(k),15);
  HeelLearning unstable=new HeelLearning();for(int i=0;i<300;i++)unstable.sample(k,15,i%2==0?4:8);
  check(Double.isNaN(unstable.target(k)));
  System.out.println("Polar interpolation, VMG, and heel-learning checks passed.");
 }
}
