        # High word is the panel. Each byte gives the two endpoints of a vertex
        # on the reference prism (identical for an original vertex).
        self.tags=(np.asarray(faces,dtype='<u8')+1)<<32
        if k>1:
            def labels(index):
                panel=self.tri[faces]
                v=self.col[index]
                assert np.all(v>=0)
                hit=panel[:,None,:]==v[:,:,None]
                assert np.all(hit.sum(axis=2)==1)
                level=self.step[index]
                stopped=self.end[v]<k
                assert np.all(np.where(stopped,level==self.end[v],(level==k)|(level==k-1)))
                return (np.argmax(hit,axis=2)+np.where(stopped,6,3*(level==k))).astype('<u8')
            if ends is None:
                low=high=labels(slot)
            else:
                index=unique_key(nodes['id'],ends)
                low,high=labels(index[:,:,0]),labels(index[:,:,1])
                assert np.array_equal(low==high,original)
            for i in range(4):
                self.tags|=(low[:,i]+16*high[:,i])<<(8*i)
