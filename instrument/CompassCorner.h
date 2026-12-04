#pragma once
// Protected disk encloses the entire rotating rose and both wind arrows,
// including outline stroke. Labels must remain outside it, even at maximum wind speed.
constexpr int compassCenterX=240,compassCenterY=208,compassKeepout=230;
inline bool compassCornerFits(int x,int y,int w,int h){
 if(x<0||y<0||w<=0||h<=0||x+w>480||y+h>480)return false;
 int nx=compassCenterX<x?x:compassCenterX>x+w?x+w:compassCenterX;
 int ny=compassCenterY<y?y:compassCenterY>y+h?y+h:compassCenterY;
 int dx=nx-compassCenterX,dy=ny-compassCenterY;
 return dx*dx+dy*dy>=compassKeepout*compassKeepout;
}
