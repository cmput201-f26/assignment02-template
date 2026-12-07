#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include "assg.h"


//Node Setup


//Function that makes the nodes
Node* create_node(int x, int y, int g, int h, Node *parent){
   Node *myNode = malloc(sizeof(Node));
   if (myNode != NULL){
    myNode -> x = x;
    myNode -> y = y;
    myNode -> g = g;
    myNode -> h = h;
    myNode -> f = g+h;
    myNode -> parent = parent;

    


   } return myNode;

}

//Comparison nodes for checking priority
//Not in assg.h, can keep static
static int compare_nodes(const Node *a, const Node *b){
    if (a->f < b->f) return -1;
    if (a->f > b->f) return 1;

    if (a->h < b->h) return -1;
    if (a->h > b->h) return 1;

    if (a->x < b->x) return -1;
    if (a->x > b->x) return 1;

    if (a->y < b->y) return -1;
    if (a->y > b->y) return 1;

    return 0;
}

//heap initializer
void heap_init(MinHeap *heap){
    heap->data = NULL;
    heap->size = 0;
    heap->capacity = 0;

}

//heap_insert
void heap_insert(MinHeap *heap, Node *node){
    int new_cap;
    if(heap ==NULL || node == NULL){
        return;
    }
    if (heap->size == heap->capacity){
        if(heap->capacity ==0){
            new_cap = 16;

        }else{
            new_cap = heap->capacity *2;
        
        }

    //generated with "how to properly use realloc in my code"
    Node **temp = realloc(heap->data, new_cap * sizeof(Node *));
    if (temp == NULL){
        return;
    }
    heap->data = temp;
    heap->capacity = new_cap;
    }
    int index = heap->size;
    heap->data[index]=node;
    heap->size++;
    heapify_up(heap,index);
}


Node* heap_extract_min(MinHeap *heap){
    if (heap == NULL || heap->size == 0){
        return NULL;
    }
    Node *min_node = heap->data[0];
    heap->size--;
    if (heap->size >0){
        heap->data[0] = heap->data[heap->size];
        
    }
    heapify_down(heap, 0);
    return min_node;
}

//Swap nodes
//Makes heapify up/down easier to read
static void swap_nodes( Node **a, Node **b){
    Node *temp = *a;
     *a = *b;
    *b =  temp;

}



//heapify up

void heapify_up(MinHeap *heap, int index){
    if (heap == NULL || index <=0){
        return;
    }
    while (index >0){
        int parent = (index-1)/2;

        //generated with "how to properly fix my compare_node function call"
        if(compare_nodes(heap->data[index], heap->data[parent]) <0 ){
            swap_nodes(&heap->data[index], &heap->data[parent]);
            index=parent;
        }else{break;}
        

    }
}

void heapify_down(MinHeap *heap, int index){
    if (heap == NULL || index <0 || index >= heap->size){
        return;
    }
    while (1){
        int left = 2 *index + 1;
        int  right = 2 * index + 2;
        int smallest = index;


        //generated with "explain to me the logic and how to combine if statement with making children"
        
        if(left < heap->size && compare_nodes(heap->data[left], heap->data[smallest]) <0 ){
            smallest = left;
        }  
        if(right < heap->size && compare_nodes(heap->data[right], heap->data[smallest]) <0){
            smallest = right;
        }
        if (smallest != index){
            swap_nodes (&heap->data[index], &heap->data[smallest]);
            index = smallest;
        }else{break;}

    }
}

int heap_find(const MinHeap *heap, int x, int y){
    if (heap ==NULL || heap->data == NULL){
        return -1;
    }
    for(int i =0; i < heap->size; i++){
        if( heap-> data[i] != NULL && heap->data[i]->x ==x && heap->data[i]->y ==y){
            return i;
        }


    }return -1;
    
}

//heap decrease
void heap_decrease_key(MinHeap *heap, int index, int new_g, int new_h){
    if (heap ==NULL ||heap->data ==NULL ||index <0 || index >=heap->size || heap->data[index] ==NULL){
        return;
    }

    //done with assistance of "give me a walkthrough of heap decrease in words"
    Node *node = heap->data[index];
    node->g = new_g;
    node ->f = node->g  + node->h;
    node ->h = new_h;
    heapify_up(heap,index);
    

}



bool heap_is_empty(const MinHeap *heap){
    if(heap == NULL){
        return true;
    }
    return(heap->size == 0);
        
    
    
}

void heap_free(MinHeap *heap){
    if (heap ==NULL || heap->data ==NULL){
        return;
    }
    
    for(int i=0; i < heap->size ; i++){
        free(heap->data[i]);
        heap->data[i] = NULL;
    }
    free(heap->data);
    heap->data = NULL;
    heap->size =0;
    heap->capacity =0;
    
}

int main(){


    // initialize node 
    Node *tNode = create_node(1,2,3,4, NULL);
    

    printf("%d\n", tNode ->x);//test
    printf("Hi \n");



    free(tNode); //Free's up space


}