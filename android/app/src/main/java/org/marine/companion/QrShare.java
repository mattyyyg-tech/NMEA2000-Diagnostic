package org.marine.companion;
import android.app.*;
import android.content.*;
import android.graphics.*;
import android.widget.*;
final class QrShare {
 static final String PAGE="https://github.com/mattyyyg-tech/NMEA2000-Diagnostic/releases/tag/android-latest";
 // ISO QR matrix, including four-module quiet zone, encodes PAGE; no network or library required.
 static final long[] ROWS={0x000000000000L,0x000000000000L,0x000000000000L,0x000000000000L,0x01fdfc0487f0L,0x0104dbd19410L,0x0175a2fbb5d0L,0x0174c94dc5d0L,0x0174fae0c5d0L,0x0105d25d8410L,0x01fd555557f0L,0x0000e6307000L,0x014698111250L,0x0030d0bbb630L,0x01bda2be2550L,0x00333c575d80L,0x00fdfb903690L,0x0159b2232690L,0x00f6c3bbbcd0L,0x00fb8c416fa0L,0x012c07133e20L,0x00dba976f6b0L,0x00e781a2bb10L,0x01604b575a80L,0x001f109656a0L,0x00d082333c10L,0x01b5f36760d0L,0x01b32c615f80L,0x00b55e337410L,0x0080986bbed0L,0x01ad7efa2490L,0x007b84545080L,0x01a746723fb0L,0x0001b27fb100L,0x01fdeba21510L,0x0104d0147120L,0x017463f33f00L,0x01749d33c9e0L,0x01757d6bab10L,0x01042f015180L,0x01fd58531a10L,0x000000000000L,0x000000000000L,0x000000000000L,0x000000000000L};
 static void show(Activity a){
  int n=ROWS.length,k=12;Bitmap b=Bitmap.createBitmap(n*k,n*k,Bitmap.Config.ARGB_8888);b.eraseColor(Color.WHITE);Canvas c=new Canvas(b);Paint p=new Paint();p.setColor(Color.BLACK);for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(((ROWS[y]>>(n-1-x))&1)!=0)c.drawRect(x*k,y*k,(x+1)*k,(y+1)*k,p);
  LinearLayout layout=new LinearLayout(a);layout.setOrientation(1);layout.setPadding(16,16,16,16);TextView hint=new TextView(a);hint.setText("Scan with another phone's camera to open the latest verified Android download page. Internet is required.");layout.addView(hint);ImageView img=new ImageView(a);img.setImageBitmap(b);img.setContentDescription("QR code for latest Marine Instruments Android release");img.setAdjustViewBounds(true);int size=Math.min(a.getResources().getDisplayMetrics().widthPixels,a.getResources().getDisplayMetrics().heightPixels)*2/3;LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(size,size);lp.gravity=android.view.Gravity.CENTER;layout.addView(img,lp);
  new AlertDialog.Builder(a).setTitle("Share Marine Instruments").setView(layout).setNegativeButton("Close",null).setPositiveButton("Share link",(d,w)->{Intent i=new Intent(Intent.ACTION_SEND);i.setType("text/plain");i.putExtra(Intent.EXTRA_TEXT,PAGE);a.startActivity(Intent.createChooser(i,"Share Android download"));}).show();
 }
}
