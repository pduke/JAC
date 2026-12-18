/* JAC - JSON Automation Console | Paul Duke | MIT | 2026-12-17 */
package org.jac.console.application;

/** Minimum-preserving proportional allocation, in native pixel units. */
public final class Allocation {
    private Allocation() {}
    public static int[] split(int available, int[] minimum, double[] weights) {
        int[] sizes=new int[minimum.length];
        double max=0;
        for (double weight:weights) max=Math.max(max,weight);
        double[] w=new double[weights.length];
        double total=0;
        long left=available;
        for (int i=0;i<sizes.length;++i) {
            if (weights[i]<=0) { sizes[i]=minimum[i]; left-=sizes[i]; }
            else { sizes[i]=-1; w[i]=weights[i]/max; total+=w[i]; }
        }
        boolean changed;
        do {
            changed=false;
            for (int i=0;i<sizes.length;++i) {
                if (sizes[i]<0 && (total<=0 || left<=0 || left*w[i]/total<minimum[i])) {
                    sizes[i]=minimum[i]; left-=sizes[i]; total-=w[i]; changed=true;
                }
            }
        } while (changed);
        for (int i=0;i<sizes.length;++i) {
            if (sizes[i]>=0) continue;
            long next=total>0?Math.round(Math.max(0,left)*w[i]/total):minimum[i];
            sizes[i]=(int)Math.max(minimum[i],Math.min(Integer.MAX_VALUE,next));
            left-=sizes[i]; total-=w[i];
        }
        return sizes;
    }
}
